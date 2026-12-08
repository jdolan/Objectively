/*
 * Objectively: Ultra-lightweight object oriented framework for GNU C.
 * Copyright (C) 2014 Jay Dolan <jay@jaydolan.com>
 *
 * This software is provided 'as-is', without any express or implied
 * warranty. In no event will the authors be held liable for any damage
 * arising from the use of this software.
 */

#include <assert.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>

#include "Array.h"
#include "File.h"
#include "Pipe.h"
#include "PipeStream.h"
#include "Process.h"
#include "String.h"

#if defined(__APPLE__)
 #include <TargetConditionals.h>
#endif

#if defined(_WIN32)
 #include <Windows.h>
#elif !defined(TARGET_OS_IPHONE) || !TARGET_OS_IPHONE
 #include <fcntl.h>
 #include <pthread.h>
 #include <signal.h>
 #include <sys/wait.h>
 #include <unistd.h>
#endif

#define _Class _Process

typedef struct {
#if defined(_WIN32)
  PROCESS_INFORMATION process;
#elif !defined(TARGET_OS_IPHONE) || !TARGET_OS_IPHONE
  pid_t process;
#endif
} ProcessData;

#if !defined(_WIN32) && (!defined(TARGET_OS_IPHONE) || !TARGET_OS_IPHONE)
static pthread_mutex_t launchMutex = PTHREAD_MUTEX_INITIALIZER;
#endif

static void freeArguments(char **args) {

  if (args) {
    for (size_t i = 0; args[i]; i++) {
      free(args[i]);
    }
    free(args);
  }
}

static void closeStreams(Process *self) {
  self->input = release(self->input);
  self->output = release(self->output);
  self->error = release(self->error);
}

static bool initStreams(Process *self, File *input, File *output, File *error) {

  self->input = (Stream *) $(alloc(PipeStream), initWithFile, input);
  if (!self->input) {
    return false;
  }

  self->output = (Stream *) $(alloc(PipeStream), initWithFile, output);
  if (!self->output) {
    self->input = release(self->input);
    return false;
  }

  self->error = (Stream *) $(alloc(PipeStream), initWithFile, error);
  if (!self->error) {
    self->output = release(self->output);
    self->input = release(self->input);
    return false;
  }

  return true;
}

static bool appendBytes(char *commandLine, size_t capacity, size_t *length,
                        const char *bytes, size_t count) {

  if (*length > capacity - count - 1) {
    return false;
  }

  memcpy(commandLine + *length, bytes, count);
  *length += count;
  return true;
}

static bool appendBackslashes(char *commandLine, size_t capacity,
                              size_t *length, size_t count) {

  if (*length > capacity - count - 1) {
    return false;
  }

  memset(commandLine + *length, '\\', count);
  *length += count;
  return true;
}

static bool appendArgument(char *commandLine, size_t capacity, size_t *length,
                           const char *arg) {

  const bool quote = !arg[0] || strpbrk(arg, " \t\n\v\"") != NULL;
  if (quote && !appendBytes(commandLine, capacity, length, "\"", 1)) {
    return false;
  }

  size_t backslashes = 0;
  for (const char *c = arg; ; c++) {
    if (*c == '\\') {
      backslashes++;
      continue;
    }

    if (*c == '"') {
      if (!appendBackslashes(commandLine, capacity, length, backslashes * 2 + 1) ||
          !appendBytes(commandLine, capacity, length, "\"", 1)) {
        return false;
      }
    } else if (!*c) {
      if (!appendBackslashes(commandLine, capacity, length,
                             backslashes * (quote ? 2 : 1))) {
        return false;
      }
      break;
    } else if (!appendBackslashes(commandLine, capacity, length, backslashes) ||
               !appendBytes(commandLine, capacity, length, c, 1)) {
      return false;
    }

    backslashes = 0;
  }

  return !quote || appendBytes(commandLine, capacity, length, "\"", 1);
}

#if defined(_WIN32)

typedef struct {
  Pipe *input;
  Pipe *output;
  Pipe *error;
} ProcessPipes;

static void closePipes(ProcessPipes *pipes) {
  pipes->input = release(pipes->input);
  pipes->output = release(pipes->output);
  pipes->error = release(pipes->error);
}

static bool createPipes(ProcessPipes *pipes) {

  pipes->input = $(alloc(Pipe), init, false, true);
  pipes->output = $(alloc(Pipe), init, true, false);
  pipes->error = $(alloc(Pipe), init, true, false);
  if (!pipes->input || !pipes->output || !pipes->error) {
    closePipes(pipes);
    return false;
  }

  return true;
}

#elif !defined(TARGET_OS_IPHONE) || !TARGET_OS_IPHONE

typedef struct {
  Pipe *input;
  Pipe *output;
  Pipe *error;
} ProcessPipes;

static void closePipes(ProcessPipes *pipes) {
  pipes->input = release(pipes->input);
  pipes->output = release(pipes->output);
  pipes->error = release(pipes->error);
}

static bool createPipes(ProcessPipes *pipes) {

  pipes->input = $(alloc(Pipe), init, false, true);
  pipes->output = $(alloc(Pipe), init, true, false);
  pipes->error = $(alloc(Pipe), init, true, false);
  if (!pipes->input || !pipes->output || !pipes->error) {
    closePipes(pipes);
    return false;
  }

  return true;
}

static FileHandle duplicateStandard(FileHandle fd) {

  const FileHandle duplicate = fcntl(fd, F_DUPFD, STDERR_FILENO + 1);
  if (duplicate != -1) {
    const int flags = fcntl(duplicate, F_GETFD);
    if (flags == -1 || fcntl(duplicate, F_SETFD, flags | FD_CLOEXEC) == -1) {
      close(duplicate);
      return -1;
    }
  }
  return duplicate;
}

static bool createErrorPipe(FileHandle descriptors[2]) {

  if (pipe(descriptors) != 0) {
    return false;
  }

  for (size_t i = 0; i < 2; i++) {
    const int flags = fcntl(descriptors[i], F_GETFD);
    if (flags == -1 ||
        fcntl(descriptors[i], F_SETFD, flags | FD_CLOEXEC) == -1) {
      close(descriptors[0]);
      close(descriptors[1]);
      return false;
    }
  }

  for (size_t i = 0; i < 2; i++) {
    if (descriptors[i] <= STDERR_FILENO) {
      const FileHandle duplicate = duplicateStandard(descriptors[i]);
      close(descriptors[i]);
      if (duplicate == -1) {
        close(descriptors[0]);
        close(descriptors[1]);
        return false;
      }
      descriptors[i] = duplicate;
    }
  }

  return true;
}

static void closeChildPipes(const ProcessPipes *pipes) {

  const FileHandle descriptors[] = {
    pipes->input->read->descriptor->handle,
    pipes->input->write->descriptor->handle,
    pipes->output->read->descriptor->handle,
    pipes->output->write->descriptor->handle,
    pipes->error->read->descriptor->handle,
    pipes->error->write->descriptor->handle,
  };
  for (size_t i = 0; i < sizeof(descriptors) / sizeof(*descriptors); i++) {
    if (descriptors[i] > STDERR_FILENO) {
      close(descriptors[i]);
    }
  }
}

static void exec(const ProcessPipes *pipes, FileHandle errorPipeFd,
                 char * const *args) {

  const FileHandle input = duplicateStandard(pipes->input->read->descriptor->handle);
  const FileHandle output = duplicateStandard(pipes->output->write->descriptor->handle);
  const FileHandle error = duplicateStandard(pipes->error->write->descriptor->handle);

  if (input == -1 || output == -1 || error == -1) {
    const int errorCode = errno;
    write(errorPipeFd, &errorCode, sizeof(errorCode));
    _exit(127);
  }
  if (dup2(input, STDIN_FILENO) == -1 ||
      dup2(output, STDOUT_FILENO) == -1 ||
      dup2(error, STDERR_FILENO) == -1) {
    const int errorCode = errno;
    write(errorPipeFd, &errorCode, sizeof(errorCode));
    _exit(127);
  }

  closeChildPipes(pipes);
  if (input > STDERR_FILENO) {
    close(input);
  }
  if (output > STDERR_FILENO) {
    close(output);
  }
  if (error > STDERR_FILENO) {
    close(error);
  }

  execvp(args[0], args);
  const int errorCode = errno;
  write(errorPipeFd, &errorCode, sizeof(errorCode));
  _exit(127);
}

#endif

#pragma mark - Object

/**
 * @see Object::copy(const Object *)
 */
static Object *copy(const Object *self) {

  (void) self;
  return NULL;
}

/**
 * @see Object::dealloc(Object *)
 */
static void dealloc(Object *self) {

  Process *this = (Process *) self;
  if (this->data && !this->isWaited) {
    $(this, kill, true);
    $(this, wait, true, NULL);
  }

  closeStreams(this);
  freeArguments(this->args);
  free(this->data);
  super(Object, self, dealloc);
}

#pragma mark - Process

static bool spawn(Process *self);

/**
 * @fn Array *Process::arguments(const Process *self)
 * @memberof Process
 */
static Array *arguments(const Process *self) {

  Array *array = $(alloc(Array), init);
  if (!array) {
    return NULL;
  }

  for (size_t i = 0; self->args[i]; i++) {
    String *arg = str(self->args[i]);
    if (!arg) {
      return release(array);
    }
    $(array, addObject, arg);
    release(arg);
  }

  return array;
}

/**
 * @fn String *Process::commandLine(const Process *self)
 * @memberof Process
 */
static String *commandLine(const Process *self) {

  size_t capacity = 1;
  for (size_t i = 0; self->args[i]; i++) {
    capacity += strlen(self->args[i]) * 2 + 3;
  }

  char *commandLine = malloc(capacity);
  if (!commandLine) {
    return NULL;
  }

  size_t length = 0;
  for (size_t i = 0; self->args[i]; i++) {
    if (i && !appendBytes(commandLine, capacity, &length, " ", 1)) {
      free(commandLine);
      return NULL;
    }
    if (!appendArgument(commandLine, capacity, &length, self->args[i])) {
      free(commandLine);
      return NULL;
    }
  }

  commandLine[length] = '\0';
  String *line = $(alloc(String), initWithCharacters, commandLine);
  free(commandLine);
  return line;
}

/**
 * @fn Process *Process::initWithArguments(Process *self, const char * const *args)
 * @memberof Process
 */
static Process *initWithArgs(Process *self, const char * const *args) {

  assert(args);
  assert(args[0]);

  self = (Process *) super(Object, self, init);
  if (self) {
    size_t count = 0;
    while (args[count]) {
      count++;
    }

    self->args = calloc(count + 1, sizeof(*self->args));
    if (!self->args) {
      return release(self);
    }

    for (size_t i = 0; i < count; i++) {
      self->args[i] = strdup(args[i]);
      if (!self->args[i]) {
        return release(self);
      }
    }

    self->exitCode = -1;
    if (!spawn(self)) {
      return release(self);
    }
  }

  return self;
}

/**
 * @fn bool Process::isRunning(const Process *self)
 * @memberof Process
 */
static bool isRunning(const Process *self) {

  if (!self->data || self->isWaited) {
    return false;
  }

  return !$( (Process *) self, wait, false, NULL);
}

/**
 * @fn bool Process::kill(Process *self, bool force)
 * @memberof Process
 */
static bool terminate(Process *self, bool force) {

  if (!self->data || self->isWaited) {
    return false;
  }

#if defined(_WIN32)
  if (!force) {
    return false;
  }
  return TerminateProcess(((ProcessData *) self->data)->process.hProcess, 1) != 0;
#elif !defined(TARGET_OS_IPHONE) || !TARGET_OS_IPHONE
  return kill(((ProcessData *) self->data)->process, force ? SIGKILL : SIGTERM) == 0;
#else
  (void) force;
  return false;
#endif
}

static bool spawn(Process *self) {

  if (!self->args || !self->args[0]) {
    return false;
  }

#if defined(_WIN32)
  ProcessPipes pipes = { 0 };
  if (!createPipes(&pipes)) {
    return false;
  }

  String *line = $(self, commandLine);
  if (!line) {
    closePipes(&pipes);
    return false;
  }

  STARTUPINFOEXA startup = {
    .StartupInfo = {
      .cb = sizeof(startup),
    },
  };
  SIZE_T attributeSize = 0;
  startup.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
  startup.StartupInfo.hStdInput = pipes.input->read->descriptor->handle;
  startup.StartupInfo.hStdOutput = pipes.output->write->descriptor->handle;
  startup.StartupInfo.hStdError = pipes.error->write->descriptor->handle;

  InitializeProcThreadAttributeList(NULL, 1, 0, &attributeSize);
  if (GetLastError() != ERROR_INSUFFICIENT_BUFFER) {
    release(line);
    closePipes(&pipes);
    return false;
  }

  startup.lpAttributeList = HeapAlloc(GetProcessHeap(), 0, attributeSize);
  if (!startup.lpAttributeList ||
      !InitializeProcThreadAttributeList(startup.lpAttributeList, 1, 0, &attributeSize)) {
    if (startup.lpAttributeList) {
      HeapFree(GetProcessHeap(), 0, startup.lpAttributeList);
    }
    release(line);
    closePipes(&pipes);
    return false;
  }

  const HANDLE handles[] = {
    pipes.input->read->descriptor->handle,
    pipes.output->write->descriptor->handle,
    pipes.error->write->descriptor->handle,
  };
  if (!UpdateProcThreadAttribute(startup.lpAttributeList, 0,
                                 PROC_THREAD_ATTRIBUTE_HANDLE_LIST,
                                 (void *) handles, sizeof(handles), NULL, NULL)) {
    DeleteProcThreadAttributeList(startup.lpAttributeList);
    HeapFree(GetProcessHeap(), 0, startup.lpAttributeList);
    release(line);
    closePipes(&pipes);
    return false;
  }

  ProcessData *data = calloc(1, sizeof(*data));
  if (!data) {
    DeleteProcThreadAttributeList(startup.lpAttributeList);
    HeapFree(GetProcessHeap(), 0, startup.lpAttributeList);
    release(line);
    closePipes(&pipes);
    return false;
  }

  PROCESS_INFORMATION process = { 0 };
  const BOOL created = CreateProcessA(NULL, line->chars, NULL, NULL, TRUE,
                                      EXTENDED_STARTUPINFO_PRESENT,
                                      NULL, NULL, &startup.StartupInfo, &process);

  DeleteProcThreadAttributeList(startup.lpAttributeList);
  HeapFree(GetProcessHeap(), 0, startup.lpAttributeList);
  release(line);

  if (!created) {
    free(data);
    closePipes(&pipes);
    return false;
  }

  CloseHandle(process.hThread);
  $(pipes.input, closeRead);
  $(pipes.output, closeWrite);
  $(pipes.error, closeWrite);

  data->process = process;
  self->data = data;

  if (!initStreams(self, pipes.input->write, pipes.output->read, pipes.error->read)) {
    $(self, kill, true);
    $(self, wait, true, NULL);
    closePipes(&pipes);
    return false;
  }
  closePipes(&pipes);
#elif !defined(TARGET_OS_IPHONE) || !TARGET_OS_IPHONE
  ProcessPipes pipes = { 0 };
  if (pthread_mutex_lock(&launchMutex) != 0) {
    return false;
  }
  if (!createPipes(&pipes)) {
    pthread_mutex_unlock(&launchMutex);
    return false;
  }

  FileHandle errorPipe[2];
  if (!createErrorPipe(errorPipe)) {
    pthread_mutex_unlock(&launchMutex);
    closePipes(&pipes);
    return false;
  }

  ProcessData *data = calloc(1, sizeof(*data));
  if (!data) {
    pthread_mutex_unlock(&launchMutex);
    close(errorPipe[0]);
    close(errorPipe[1]);
    closePipes(&pipes);
    return false;
  }

  const pid_t process = fork();
  if (process < 0) {
    pthread_mutex_unlock(&launchMutex);
    free(data);
    close(errorPipe[0]);
    close(errorPipe[1]);
    closePipes(&pipes);
    return false;
  }

  if (process == 0) {
    close(errorPipe[0]);
    exec(&pipes, errorPipe[1], self->args);
  }

  pthread_mutex_unlock(&launchMutex);
  close(errorPipe[1]);
  int childError = 0;
  size_t errorLength = 0;
  bool errorReading = true;
  while (errorLength < sizeof(int)) {
    const ssize_t count = read(errorPipe[0], (char *) &childError + errorLength,
                                sizeof(int) - errorLength);
    if (count < 0 && errno == EINTR) {
      continue;
    }
    if (count < 0) {
      errorReading = false;
      break;
    }
    if (count <= 0) {
      break;
    }
    errorLength += (size_t) count;
  }
  close(errorPipe[0]);

  if (!errorReading || errorLength != 0) {
    int status;
    while (waitpid(process, &status, 0) < 0 && errno == EINTR) {
    }
    free(data);
    closePipes(&pipes);
    return false;
  }

  $(pipes.input, closeRead);
  $(pipes.output, closeWrite);
  $(pipes.error, closeWrite);

  data->process = process;
  self->data = data;

  if (!initStreams(self, pipes.input->write, pipes.output->read, pipes.error->read)) {
    $(self, kill, true);
    $(self, wait, true, NULL);
    closePipes(&pipes);
    return false;
  }
  closePipes(&pipes);
#else
  return false;
#endif

  return true;
}

/**
 * @fn bool Process::wait(Process *self, bool block, int *exitCode)
 * @memberof Process
 */
static bool waitForExit(Process *self, bool block, int *exitCode) {

  if (!self->data) {
    return false;
  }
  if (self->isWaited) {
    if (exitCode) {
      *exitCode = self->exitCode;
    }
    return true;
  }

  ProcessData *data = self->data;
#if defined(_WIN32)
  const DWORD result = WaitForSingleObject(data->process.hProcess, block ? INFINITE : 0);
  if (result == WAIT_TIMEOUT) {
    return false;
  }

  DWORD code;
  if (result != WAIT_OBJECT_0 || !GetExitCodeProcess(data->process.hProcess, &code)) {
    return false;
  }
  self->exitCode = (int) code;
  CloseHandle(data->process.hProcess);
  data->process.hProcess = NULL;
#elif !defined(TARGET_OS_IPHONE) || !TARGET_OS_IPHONE
  int status;
  pid_t result;
  do {
    result = waitpid(data->process, &status, block ? 0 : WNOHANG);
  } while (result < 0 && errno == EINTR);
  if (result == 0 || result != data->process) {
    return false;
  }

  self->exitCode = WIFEXITED(status) ? WEXITSTATUS(status)
                                     : WIFSIGNALED(status) ? 128 + WTERMSIG(status) : -1;
#else
  return false;
#endif

  self->isWaited = true;
  if (exitCode) {
    *exitCode = self->exitCode;
  }
  return true;
}

#pragma mark - Class lifecycle

/**
 * @see Class::initialize(Class *)
 */
static void initialize(Class *clazz) {

  ObjectInterface *object = (ObjectInterface *) clazz->interface;
  object->copy = copy;
  object->dealloc = dealloc;

  ProcessInterface *process = (ProcessInterface *) clazz->interface;
  process->arguments = arguments;
  process->commandLine = commandLine;
  process->initWithArguments = initWithArgs;
  process->isRunning = isRunning;
  process->kill = terminate;
  process->wait = waitForExit;
}

/**
 * @fn Class *Process::_Process(void)
 * @brief The Process archetype.
 * @return The Process Class.
 * @memberof Process
 */
Class *_Process(void) {
  static Class *clazz;
  static Once once;

  do_once(&once, {
    clazz = _initialize(&(const ClassDef) {
      .name = "Process",
      .superclass = _Object(),
      .instanceSize = sizeof(Process),
      .interfaceSize = sizeof(ProcessInterface),
      .initialize = initialize,
    });
  });

  return clazz;
}

#undef _Class
