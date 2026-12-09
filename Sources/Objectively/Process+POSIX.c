/*
 * Objectively: Ultra-lightweight object oriented framework for GNU C.
 * Copyright (C) 2014 Jay Dolan <jay@jaydolan.com>
 *
 * This software is provided 'as-is', without any express or implied
 * warranty. In no event will the authors be held liable for any damage
 * arising from use of this software.
 */

#if defined(__APPLE__)
 #include <TargetConditionals.h>
#endif

#if !defined(_WIN32) && (!defined(TARGET_OS_IPHONE) || !TARGET_OS_IPHONE)

#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <signal.h>
#include <spawn.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>

#include "File.h"
#include "Pipe.h"
#include "Process.h"

extern void Process_ClosePipes(Process *self);

extern char **environ;

static pthread_mutex_t launchMutex = PTHREAD_MUTEX_INITIALIZER;

static bool createPipes(Process *self) {

  self->inputPipe = $(alloc(Pipe), init, true, true);
  self->outputPipe = $(alloc(Pipe), init, true, true);
  self->errorPipe = $(alloc(Pipe), init, true, true);
  if (!self->inputPipe || !self->outputPipe || !self->errorPipe) {
    Process_ClosePipes(self);
    return false;
  }

  return true;
}

static bool moveAboveStandard(FileDescriptor *descriptor) {

  if (descriptor->handle > STDERR_FILENO) {
    return true;
  }

  const FileHandle duplicate = fcntl(descriptor->handle, F_DUPFD, STDERR_FILENO + 1);
  if (duplicate == -1) {
    return false;
  }

  const int flags = fcntl(duplicate, F_GETFD);
  if (flags == -1 ||
      fcntl(duplicate, F_SETFD, flags | FD_CLOEXEC) == -1) {
    close(duplicate);
    return false;
  }

  $(descriptor, close);
  descriptor->handle = duplicate;
  return true;
}

static bool normalizePipes(Process *self) {

  File *files[] = {
    self->inputPipe->read,
    self->inputPipe->write,
    self->outputPipe->read,
    self->outputPipe->write,
    self->errorPipe->read,
    self->errorPipe->write,
  };

  for (size_t i = 0; i < sizeof(files) / sizeof(*files); i++) {
    if (!moveAboveStandard(files[i]->descriptor)) {
      return false;
    }
  }

  return true;
}

bool Process_Spawn(Process *self) {

  if (pthread_mutex_lock(&launchMutex) != 0) {
    return false;
  }

  if (!createPipes(self)) {
    pthread_mutex_unlock(&launchMutex);
    return false;
  }

  if (!normalizePipes(self)) {
    pthread_mutex_unlock(&launchMutex);
    Process_ClosePipes(self);
    return false;
  }

  posix_spawn_file_actions_t actions;
  if (posix_spawn_file_actions_init(&actions) != 0) {
    pthread_mutex_unlock(&launchMutex);
    Process_ClosePipes(self);
    return false;
  }

  const bool actionsAdded =
      posix_spawn_file_actions_adddup2(
          &actions, self->inputPipe->read->descriptor->handle, STDIN_FILENO) == 0 &&
      posix_spawn_file_actions_adddup2(
          &actions, self->outputPipe->write->descriptor->handle, STDOUT_FILENO) == 0 &&
      posix_spawn_file_actions_adddup2(
          &actions, self->errorPipe->write->descriptor->handle, STDERR_FILENO) == 0;
  if (!actionsAdded) {
    posix_spawn_file_actions_destroy(&actions);
    pthread_mutex_unlock(&launchMutex);
    Process_ClosePipes(self);
    return false;
  }

  const int result = posix_spawnp((pid_t *) &self->pid, self->args[0], &actions, NULL, self->args, environ);
  posix_spawn_file_actions_destroy(&actions);
  pthread_mutex_unlock(&launchMutex);
  if (result != 0) {
    Process_ClosePipes(self);
    return false;
  }

  $(self->inputPipe, closeRead);
  $(self->outputPipe, closeWrite);
  $(self->errorPipe, closeWrite);

  return true;
}

bool Process_Kill(Process *self, bool force) {
  return kill((pid_t) self->pid, force ? SIGKILL : SIGTERM) == 0;
}

bool Process_Wait(Process *self, bool block, int *exitCode) {

  int status;
  pid_t result;
  do {
    result = waitpid((pid_t) self->pid, &status, block ? 0 : WNOHANG);
  } while (result < 0 && errno == EINTR);
  if (result == 0 || result != (pid_t) self->pid) {
    return false;
  }

  if (exitCode) {
    *exitCode = WIFEXITED(status) ? WEXITSTATUS(status)
                                  : WIFSIGNALED(status) ? 128 + WTERMSIG(status) : -1;
  }
  return true;
}

#elif !defined(_WIN32)

#include "Process.h"

bool Process_Spawn(Process *self) {
  (void) self;
  return false;
}

bool Process_Kill(Process *self, bool force) {
  (void) self;
  (void) force;
  return false;
}

bool Process_Wait(Process *self, bool block, int *exitCode) {
  (void) self;
  (void) block;
  (void) exitCode;
  return false;
}

#endif
