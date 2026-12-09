/*
 * Objectively: Ultra-lightweight object oriented framework for GNU C.
 * Copyright (C) 2014 Jay Dolan <jay@jaydolan.com>
 *
 * This software is provided 'as-is', without any express or implied
 * warranty. In no event will the authors be held liable for any damage
 * arising from the use of this software.
 */

#include <assert.h>
#include <stdlib.h>
#include <string.h>

#include "Array.h"
#include "File.h"
#include "Pipe.h"
#include "PipeStream.h"
#include "Process.h"
#include "String.h"

#define _Class _Process

extern bool Process_Spawn(Process *self);
extern bool Process_Kill(Process *self, bool force);
extern bool Process_Wait(Process *self, bool block, int *exitCode);

void Process_ClosePipes(Process *self) {
  self->inputPipe = release(self->inputPipe);
  self->outputPipe = release(self->outputPipe);
  self->errorPipe = release(self->errorPipe);
}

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
  if (this->pid && !this->isWaited) {
    $(this, kill, true);
    $(this, wait, true);
  }

  this->input = release(this->input);
  this->output = release(this->output);
  this->error = release(this->error);

  Process_ClosePipes(this);

  if (this->args) {
    for (size_t i = 0; this->args[i]; i++) {
      free(this->args[i]);
    }
    free(this->args);
  }

  free(this->data);

  super(Object, self, dealloc);
}

#pragma mark - Process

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
    assert(self->args);

    for (size_t i = 0; i < count; i++) {
      self->args[i] = strdup(args[i]);
      assert(self->args[i]);
    }

    self->pid = 0;
    self->exitCode = -1;

    if (!Process_Spawn(self)) {
      return release(self);
    }

    self->input = (Stream *) $(alloc(PipeStream), initWithFile, self->inputPipe->write);
    if (!self->input) {
      return release(self);
    }

    self->output = (Stream *) $(alloc(PipeStream), initWithFile, self->outputPipe->read);
    if (!self->output) {
      return release(self);
    }

    self->error = (Stream *) $(alloc(PipeStream), initWithFile, self->errorPipe->read);
    if (!self->error) {
      return release(self);
    }

    Process_ClosePipes(self);
  }

  return self;
}

/**
 * @fn bool Process::isRunning(const Process *self)
 * @memberof Process
 */
static bool isRunning(const Process *self) {

  if (!self->pid || self->isWaited) {
    return false;
  }

  return !$( (Process *) self, wait, false);
}

/**
 * @fn bool Process::kill(Process *self, bool force)
 * @memberof Process
 */
static bool terminate(Process *self, bool force) {

  if (!self->pid || self->isWaited) {
    return false;
  }

  return Process_Kill(self, force);
}

/**
 * @fn bool Process::wait(Process *self, bool block)
 * @memberof Process
 */
static bool waitForExit(Process *self, bool block) {

  if (!self->pid) {
    return false;
  }

  if (self->isWaited) {
    return true;
  }

  int code;
  if (!Process_Wait(self, block, &code)) {
    return false;
  }

  self->exitCode = code;
  self->isWaited = true;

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
