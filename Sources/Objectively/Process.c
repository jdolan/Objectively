/*
 * Objectively: Ultra-lightweight object oriented framework for GNU C.
 * Copyright (C) 2014 Jay Dolan <jay@jaydolan.com>
 *
 * This software is provided 'as-is', without any express or implied
 * warranty. In no event will the authors be held liable for any damage
 * arising from the use of this software.
 */

#include <assert.h>

#if defined(_WIN32)
#include <string.h>
#include <Windows.h>
#else
#include <errno.h>
#include <signal.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;
#endif

#include "Pipe.h"
#include "PipeStream.h"
#include "Process.h"
#include "String.h"

#define _Class _Process

#pragma mark - Object

/**
 * @see Object::copy(const Object *)
 */
static Object *copy(const Object *self) {
  return NULL;
}

/**
 * @see Object::dealloc(Object *)
 */
static void dealloc(Object *self) {

  Process *this = (Process *) self;

  if ($(this, isRunning)) {
    $(this, kill);
    $(this, wait, true);
  }

  release(this->input);
  release(this->output);
  release(this->error);

#if defined(_WIN32)
  if (this->handle) {
    CloseHandle(this->handle);
  }
#endif

  super(Object, self, dealloc);
}

#pragma mark - Process

#if defined(_WIN32)

/**
 * @brief Quotes `args` into a command line that the child splits back into `args`.
 */
static String *commandLine(const char * const *args) {

  String *string = $(alloc(String), init);
  assert(string);

  for (size_t i = 0; args[i]; i++) {
    const char *arg = args[i];
    if (i) {
      $(string, appendCharacters, " ");
    }

    if (*arg && !strpbrk(arg, " \t\n\v\"")) {
      $(string, appendCharacters, arg);
      continue;
    }

    $(string, appendCharacters, "\"");
    while (true) {
      size_t backslashes = strspn(arg, "\\");
      arg += backslashes;

      // backslashes are literal, unless they precede a quote
      if (*arg == '"' || *arg == '\0') {
        backslashes = backslashes * 2 + (*arg == '"');
      }
      while (backslashes--) {
        $(string, appendCharacters, "\\");
      }

      if (*arg == '\0') {
        break;
      }
      $(string, appendFormat, "%c", *arg++);
    }
    $(string, appendCharacters, "\"");
  }

  return string;
}

#endif

/**
 * @fn Process *Process::initWithArguments(Process *self, const char * const *args)
 * @memberof Process
 */
static Process *initWithArguments(Process *self, const char * const *args) {

  assert(args);
  assert(args[0]);

  self = (Process *) super(Object, self, init);
  if (self) {

    self->exitCode = -1;

    Pipe *input = $(alloc(Pipe), init);
    assert(input);

    self->input = (Stream *) $(alloc(PipeStream), initWithFile, input->write);
    assert(self->input);

    Pipe *output = $(alloc(Pipe), init);
    assert(output);

    self->output = (Stream *) $(alloc(PipeStream), initWithFile, output->read);
    assert(self->output);

    Pipe *error = $(alloc(Pipe), init);
    assert(error);

    self->error = (Stream *) $(alloc(PipeStream), initWithFile, error->read);
    assert(self->error);

#if defined(_WIN32)
    STARTUPINFOA startup = {
      .cb = sizeof(startup),
      .dwFlags = STARTF_USESTDHANDLES,
      .hStdInput = input->read->descriptor->handle,
      .hStdOutput = output->write->descriptor->handle,
      .hStdError = error->write->descriptor->handle,
    };

    SetHandleInformation(startup.hStdInput, HANDLE_FLAG_INHERIT, HANDLE_FLAG_INHERIT);
    SetHandleInformation(startup.hStdOutput, HANDLE_FLAG_INHERIT, HANDLE_FLAG_INHERIT);
    SetHandleInformation(startup.hStdError, HANDLE_FLAG_INHERIT, HANDLE_FLAG_INHERIT);

    String *line = commandLine(args);

    PROCESS_INFORMATION info;
    if (CreateProcessA(NULL, line->chars, NULL, NULL, TRUE, 0, NULL, NULL, &startup, &info)) {
      CloseHandle(info.hThread);
      self->handle = info.hProcess;
      self->pid = (Pid) info.dwProcessId;
    }

    release(line);
#else
    posix_spawn_file_actions_t actions;
    const int err = posix_spawn_file_actions_init(&actions)
      || posix_spawn_file_actions_adddup2(&actions, input->read->descriptor->handle, STDIN_FILENO)
      || posix_spawn_file_actions_adddup2(&actions, output->write->descriptor->handle, STDOUT_FILENO)
      || posix_spawn_file_actions_adddup2(&actions, error->write->descriptor->handle, STDERR_FILENO);
    assert(err == 0);

    pid_t pid;
    if (posix_spawnp(&pid, args[0], &actions, NULL, (char * const *) args, environ) == 0) {
      self->pid = (Pid) pid;
    }

    posix_spawn_file_actions_destroy(&actions);
#endif

    // the child holds its own ends of the pipes now, so close ours
    release(input);
    release(output);
    release(error);

    if (!self->pid) {
      self = release(self);
    }
  }

  return self;
}

/**
 * @fn bool Process::isRunning(const Process *self)
 * @memberof Process
 */
static bool isRunning(const Process *self) {
  return !$((Process *) self, wait, false);
}

/**
 * @fn bool Process::kill(Process *self)
 * @memberof Process
 */
static bool killProcess(Process *self) {

  if (!self->pid) {
    return false;
  }

  if (self->didWait) {
    return false;
  }

#if defined(_WIN32)
  return TerminateProcess(self->handle, 1);
#else
  return kill((pid_t) self->pid, SIGKILL) == 0;
#endif
}

/**
 * @fn bool Process::wait(Process *self, bool block)
 * @memberof Process
 */
static bool waitProcess(Process *self, bool block) {

  if (!self->pid) {
    return true;
  }

  if (self->didWait) {
    return true;
  }

#if defined(_WIN32)
  DWORD code;
  if (WaitForSingleObject(self->handle, block ? INFINITE : 0) != WAIT_OBJECT_0 ||
      !GetExitCodeProcess(self->handle, &code)) {
    return false;
  }

  self->exitCode = (int) code;
#else
  int status;
  pid_t pid;
  do {
    pid = waitpid((pid_t) self->pid, &status, block ? 0 : WNOHANG);
  } while (pid == -1 && errno == EINTR);

  if (pid != (pid_t) self->pid) {
    return false;
  }

  self->exitCode = WIFEXITED(status) ? WEXITSTATUS(status) : -WTERMSIG(status);
#endif

  self->didWait = true;
  return self->didWait;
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
  process->initWithArguments = initWithArguments;
  process->isRunning = isRunning;
  process->kill = killProcess;
  process->wait = waitProcess;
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
