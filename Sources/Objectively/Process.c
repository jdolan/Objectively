/*
 * Objectively: Ultra-lightweight object oriented framework for GNU C.
 * Copyright (C) 2014 Jay Dolan <jay@jaydolan.com>
 *
 * This software is provided 'as-is', without any express or implied
 * warranty. In no event will the authors be held liable for any damage
 * arising from the use of this software.
 */

#include <errno.h>
#include <assert.h>
#include <stdlib.h>
#include <string.h>

#include "PipeStream.h"
#include "Process.h"

#if defined(_WIN32)
 #include <Windows.h>
#else
 #include <signal.h>
 #include <sys/wait.h>
 #include <unistd.h>
#endif

#define _Class _Process

typedef struct {
#if defined(_WIN32)
  PROCESS_INFORMATION process;
#else
  pid_t process;
#endif
} ProcessData;

static void Process_CloseStreams(Process *self) {
  self->input = release(self->input);
  self->output = release(self->output);
  self->error = release(self->error);
}

#if defined(_WIN32)

static bool Process_AppendArgument(char *commandLine, size_t capacity, size_t *length,
                                   const char *argument) {

  const bool quote = !argument[0] || strpbrk(argument, " \t\n\v\"") != NULL;
  if (quote && *length + 1 >= capacity) {
    return false;
  }
  if (quote) {
    commandLine[(*length)++] = '"';
  }

  size_t backslashes = 0;
  for (const char *c = argument; ; c++) {
    if (*c == '\\') {
      backslashes++;
      continue;
    }

    const size_t escaped = quote
      ? backslashes * 2 + (*c == '"' || !*c ? 1 : 0)
      : backslashes;
    if (*length + escaped + 1 >= capacity) {
      return false;
    }
    for (size_t i = 0; i < escaped; i++) {
      commandLine[(*length)++] = '\\';
    }
    if (!*c) {
      break;
    }
    commandLine[(*length)++] = *c;
    backslashes = 0;
  }

  if (quote) {
    if (*length + 1 >= capacity) {
      return false;
    }
    commandLine[(*length)++] = '"';
  }

  return true;
}

static char *Process_CommandLine(const Process *self) {

  size_t capacity = 1;
  for (size_t i = 0; self->arguments[i]; i++) {
    capacity += strlen(self->arguments[i]) * 2 + 3;
  }

  char *commandLine = malloc(capacity);
  if (!commandLine) {
    return NULL;
  }

  size_t length = 0;
  for (size_t i = 0; self->arguments[i]; i++) {
    if (i && length + 1 >= capacity) {
      free(commandLine);
      return NULL;
    }
    if (i) {
      commandLine[length++] = ' ';
    }
    if (!Process_AppendArgument(commandLine, capacity, &length, self->arguments[i])) {
      free(commandLine);
      return NULL;
    }
  }
  commandLine[length] = '\0';
  return commandLine;
}

#endif

static void Process_CloseHandle(intptr_t handle) {
  if (handle == (intptr_t) -1) {
    return;
  }

#if defined(_WIN32)
  CloseHandle((HANDLE) handle);
#else
  close((int) handle);
#endif
}

static bool Process_Streams(Process *self, intptr_t input, intptr_t output, intptr_t error) {

  self->input = (Stream *) $(alloc(PipeStream), initWithHandle, input, StreamWritable, true);
  if (!self->input) {
    Process_CloseHandle(input);
    Process_CloseHandle(output);
    Process_CloseHandle(error);
    return false;
  }

  self->output = (Stream *) $(alloc(PipeStream), initWithHandle, output, StreamReadable, true);
  if (!self->output) {
    Process_CloseStreams(self);
    Process_CloseHandle(output);
    Process_CloseHandle(error);
    return false;
  }

  self->error = (Stream *) $(alloc(PipeStream), initWithHandle, error, StreamReadable, true);
  if (!self->input || !self->output || !self->error) {
    Process_CloseStreams(self);
    Process_CloseHandle(error);
    return false;
  }

  return true;
}

#pragma mark - Object

/**
 * @see Object::dealloc(Object *)
 */
static void dealloc(Object *self) {

  Process *this = (Process *) self;
  if (this->isStarted && !this->isWaited) {
    $(this, kill, true);
    $(this, wait, true, NULL);
  }

  Process_CloseStreams(this);

  if (this->arguments) {
    for (size_t i = 0; this->arguments[i]; i++) {
      free(this->arguments[i]);
    }
    free(this->arguments);
  }

  free(this->data);
  super(Object, self, dealloc);
}

#pragma mark - Process

/**
 * @fn int Process::exitCode(const Process *self)
 * @memberof Process
 */
static int exitCode(const Process *self) {
  return self->exitCode;
}

/**
 * @fn Process *Process::initWithArguments(Process *self, const char * const *arguments,
 * bool pipeStdio)
 * @memberof Process
 */
static Process *initWithArguments(Process *self, const char * const *arguments,
                                  bool pipeStdio) {

  assert(arguments);
  assert(arguments[0]);

  self = (Process *) super(Object, self, init);
  if (self) {
    size_t count = 0;
    while (arguments[count]) {
      count++;
    }

    self->arguments = calloc(count + 1, sizeof(*self->arguments));
    if (!self->arguments) {
      return release(self);
    }

    for (size_t i = 0; i < count; i++) {
      self->arguments[i] = strdup(arguments[i]);
      if (!self->arguments[i]) {
        return release(self);
      }
    }

    self->exitCode = -1;
    self->pipeStdio = pipeStdio;
  }

  return self;
}

/**
 * @fn bool Process::isRunning(const Process *self)
 * @memberof Process
 */
static bool isRunning(const Process *self) {

  if (!self->isStarted || self->isWaited) {
    return false;
  }

  return !$( (Process *) self, wait, false, NULL);
}

/**
 * @fn bool Process::kill(Process *self, bool force)
 * @memberof Process
 */
static bool terminate(Process *self, bool force) {

  if (!self->isStarted || self->isWaited) {
    return false;
  }

  ProcessData *data = self->data;
#if defined(_WIN32)
  (void) force;
  return TerminateProcess(data->process.hProcess, 1) != 0;
#else
  return kill(data->process, force ? SIGKILL : SIGTERM) == 0;
#endif
}

/**
 * @fn bool Process::start(Process *self)
 * @memberof Process
 */
static bool start(Process *self) {

  if (self->isStarted || !self->arguments) {
    return false;
  }

#if defined(_WIN32)
  HANDLE inputRead = NULL, inputWrite = NULL;
  HANDLE outputRead = NULL, outputWrite = NULL;
  HANDLE errorRead = NULL, errorWrite = NULL;

  SECURITY_ATTRIBUTES attributes = {
    .nLength = sizeof(attributes),
    .bInheritHandle = TRUE,
  };

  if (self->pipeStdio &&
      (!CreatePipe(&inputRead, &inputWrite, &attributes, 0) ||
       !CreatePipe(&outputRead, &outputWrite, &attributes, 0) ||
       !CreatePipe(&errorRead, &errorWrite, &attributes, 0) ||
       !SetHandleInformation(inputWrite, HANDLE_FLAG_INHERIT, 0) ||
       !SetHandleInformation(outputRead, HANDLE_FLAG_INHERIT, 0) ||
       !SetHandleInformation(errorRead, HANDLE_FLAG_INHERIT, 0))) {
    if (inputRead) CloseHandle(inputRead);
    if (inputWrite) CloseHandle(inputWrite);
    if (outputRead) CloseHandle(outputRead);
    if (outputWrite) CloseHandle(outputWrite);
    if (errorRead) CloseHandle(errorRead);
    if (errorWrite) CloseHandle(errorWrite);
    return false;
  }

  STARTUPINFOA startup = {
    .cb = sizeof(startup),
    .dwFlags = STARTF_USESTDHANDLES,
    .hStdInput = self->pipeStdio ? inputRead : GetStdHandle(STD_INPUT_HANDLE),
    .hStdOutput = self->pipeStdio ? outputWrite : GetStdHandle(STD_OUTPUT_HANDLE),
    .hStdError = self->pipeStdio ? errorWrite : GetStdHandle(STD_ERROR_HANDLE),
  };
  PROCESS_INFORMATION process = { 0 };
  char *commandLine = Process_CommandLine(self);
  if (!commandLine || !CreateProcessA(NULL, commandLine, NULL, NULL, TRUE, 0, NULL, NULL,
                                       &startup, &process)) {
    free(commandLine);
    if (inputRead) CloseHandle(inputRead);
    if (inputWrite) CloseHandle(inputWrite);
    if (outputRead) CloseHandle(outputRead);
    if (outputWrite) CloseHandle(outputWrite);
    if (errorRead) CloseHandle(errorRead);
    if (errorWrite) CloseHandle(errorWrite);
    return false;
  }
  free(commandLine);

  CloseHandle(process.hThread);
  if (self->pipeStdio) {
    CloseHandle(inputRead);
    CloseHandle(outputWrite);
    CloseHandle(errorWrite);
  }

  ProcessData *data = calloc(1, sizeof(*data));
  if (!data) {
    TerminateProcess(process.hProcess, 1);
    CloseHandle(process.hProcess);
    if (inputWrite) CloseHandle(inputWrite);
    if (outputRead) CloseHandle(outputRead);
    if (errorRead) CloseHandle(errorRead);
    return false;
  }
  data->process = process;
  self->data = data;

  if (self->pipeStdio &&
      !Process_Streams(self, (intptr_t) inputWrite, (intptr_t) outputRead,
                       (intptr_t) errorRead)) {
    TerminateProcess(process.hProcess, 1);
    WaitForSingleObject(process.hProcess, INFINITE);
    CloseHandle(process.hProcess);
    free(self->data);
    self->data = NULL;
    return false;
  }
#else
  int input[2] = { -1, -1 };
  int output[2] = { -1, -1 };
  int error[2] = { -1, -1 };
  if (self->pipeStdio &&
      (pipe(input) != 0 || pipe(output) != 0 || pipe(error) != 0)) {
    if (input[0] != -1) close(input[0]);
    if (input[1] != -1) close(input[1]);
    if (output[0] != -1) close(output[0]);
    if (output[1] != -1) close(output[1]);
    if (error[0] != -1) close(error[0]);
    if (error[1] != -1) close(error[1]);
    return false;
  }

  const pid_t process = fork();
  if (process < 0) {
    if (self->pipeStdio) {
      close(input[0]); close(input[1]);
      close(output[0]); close(output[1]);
      close(error[0]); close(error[1]);
    }
    return false;
  }

  if (process == 0) {
    if (self->pipeStdio) {
      dup2(input[0], STDIN_FILENO);
      dup2(output[1], STDOUT_FILENO);
      dup2(error[1], STDERR_FILENO);
      close(input[0]); close(input[1]);
      close(output[0]); close(output[1]);
      close(error[0]); close(error[1]);
    }
    execvp(self->arguments[0], self->arguments);
    _exit(127);
  }

  if (self->pipeStdio) {
    close(input[0]);
    close(output[1]);
    close(error[1]);
  }

  ProcessData *data = calloc(1, sizeof(*data));
  if (!data) {
    kill(process, SIGKILL);
    waitpid(process, NULL, 0);
    if (self->pipeStdio) {
      close(input[1]); close(output[0]); close(error[0]);
    }
    return false;
  }
  data->process = process;
  self->data = data;

  if (self->pipeStdio &&
      !Process_Streams(self, input[1], output[0], error[0])) {
    kill(process, SIGKILL);
    waitpid(process, NULL, 0);
    free(self->data);
    self->data = NULL;
    return false;
  }
#endif

  self->isStarted = true;
  self->isWaited = false;
  return true;
}

/**
 * @fn bool Process::wait(Process *self, bool block, int *exitCode)
 * @memberof Process
 */
static bool waitForExit(Process *self, bool block, int *exitCode) {

  if (!self->isStarted) {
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
#else
  int status;
  pid_t result;
  do {
    result = waitpid(data->process, &status, block ? 0 : WNOHANG);
  } while (result < 0 && errno == EINTR);
  if (result == 0) {
    return false;
  }
  if (result != data->process) {
    return false;
  }
  self->exitCode = WIFEXITED(status) ? WEXITSTATUS(status)
                                     : WIFSIGNALED(status) ? 128 + WTERMSIG(status) : -1;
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

  ((ProcessInterface *) clazz->interface)->exitCode = exitCode;
  ((ProcessInterface *) clazz->interface)->initWithArguments = initWithArguments;
  ((ProcessInterface *) clazz->interface)->isRunning = isRunning;
  ((ProcessInterface *) clazz->interface)->kill = terminate;
  ((ProcessInterface *) clazz->interface)->start = start;
  ((ProcessInterface *) clazz->interface)->wait = waitForExit;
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
