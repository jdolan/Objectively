/*
 * Objectively: Ultra-lightweight object oriented framework for GNU C.
 * Copyright (C) 2014 Jay Dolan <jay@jaydolan.com>
 *
 * This software is provided 'as-is', without any express or implied
 * warranty. In no event will the authors be held liable for any damages
 * arising from the use of this software.
 */

#include <assert.h>

#if defined(_WIN32)
#include <Windows.h>
#else
#include <fcntl.h>
#include <unistd.h>
#endif

#include "Pipe.h"

#define _Class _Pipe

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

  $((Pipe *) self, close);

  super(Object, self, dealloc);
}

#pragma mark - Pipe

/**
 * @fn void Pipe::close(Pipe *self)
 * @memberof Pipe
 */
static void closePipe(Pipe *self) {

  $((Pipe *) self, closeRead);
  $((Pipe *) self, closeWrite);
}

/**
 * @fn void Pipe::closeRead(Pipe *self)
 * @memberof Pipe
 */
static void closeRead(Pipe *self) {
  self->read = release(self->read);
}

/**
 * @fn void Pipe::closeWrite(Pipe *self)
 * @memberof Pipe
 */
static void closeWrite(Pipe *self) {
  self->write = release(self->write);
}

/**
 * @fn Pipe *Pipe::init(Pipe *self)
 * @memberof Pipe
 */
static Pipe *init(Pipe *self) {

  self = (Pipe *) super(Object, self, init);
  if (self) {

    FileHandle handles[2];
#if defined(_WIN32)
    if (!CreatePipe(&handles[0], &handles[1], NULL, 0)) {
      return release(self);
    }
#else
    if (pipe(handles) == -1) {
      return release(self);
    }
    fcntl(handles[0], F_SETFD, FD_CLOEXEC);
    fcntl(handles[1], F_SETFD, FD_CLOEXEC);
#endif

    FileDescriptor *read = $(alloc(FileDescriptor), initWithHandle, handles[0]);
    assert(read);

    FileDescriptor *write = $(alloc(FileDescriptor), initWithHandle, handles[1]);
    assert(write);

    self->read = $(alloc(File), initWithDescriptor, read, FileReadable);
    assert(self->read);

    self->write = $(alloc(File), initWithDescriptor, write, FileWritable);
    assert(self->write);

    release(read);
    release(write);
  }

  return self;
}

/**
 * @fn bool Pipe::isReadable(const Pipe *self)
 * @memberof Pipe
 */
static bool isReadable(const Pipe *self) {
  return self->read && $(self->read, isOpen);
}

/**
 * @fn bool Pipe::isWritable(const Pipe *self)
 * @memberof Pipe
 */
static bool isWritable(const Pipe *self) {
  return self->write && $(self->write, isOpen);
}

#pragma mark - Class lifecycle

/**
 * @see Class::initialize(Class *)
 */
static void initialize(Class *clazz) {

  ObjectInterface *object = (ObjectInterface *) clazz->interface;
  object->copy = copy;
  object->dealloc = dealloc;

  PipeInterface *pipe = (PipeInterface *) clazz->interface;
  pipe->close = closePipe;
  pipe->closeRead = closeRead;
  pipe->closeWrite = closeWrite;
  pipe->init = init;
  pipe->isReadable = isReadable;
  pipe->isWritable = isWritable;
}

/**
 * @fn Class *Pipe::_Pipe(void)
 * @brief The Pipe archetype.
 * @return The Pipe Class.
 * @memberof Pipe
 */
Class *_Pipe(void) {
  static Class *clazz;
  static Once once;

  do_once(&once, {
    clazz = _initialize(&(const ClassDef) {
      .name = "Pipe",
      .superclass = _Object(),
      .instanceSize = sizeof(Pipe),
      .interfaceSize = sizeof(PipeInterface),
      .initialize = initialize,
    });
  });

  return clazz;
}

#undef _Class
