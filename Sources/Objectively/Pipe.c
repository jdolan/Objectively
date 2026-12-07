/*
 * Objectively: Ultra-lightweight object oriented framework for GNU C.
 * Copyright (C) 2014 Jay Dolan <jay@jaydolan.com>
 *
 * This software is provided 'as-is', without any express or implied
 * warranty. In no event will the authors be held liable for any damages
 * arising from the use of this software.
 */

#include "Pipe.h"

#if defined(_WIN32)
 #include <Windows.h>
 typedef HANDLE PipeHandle;
#else
 #include <fcntl.h>
 #include <unistd.h>
 typedef int PipeHandle;
#endif

#define _Class _Pipe

#pragma mark - Object

static void closeHandle(PipeHandle handle) {
#if defined(_WIN32)
  if (handle && handle != INVALID_HANDLE_VALUE) {
    CloseHandle(handle);
  }
#else
  if (handle != -1) {
    close(handle);
  }
#endif
}

static bool setCloseOnExec(PipeHandle handle, bool closeOnExec) {
#if defined(_WIN32)
  (void) handle;
  (void) closeOnExec;
  return true;
#else
  const int flags = fcntl(handle, F_GETFD);
  if (flags == -1) {
    return false;
  }

  const int updated = closeOnExec ? flags | FD_CLOEXEC : flags & ~FD_CLOEXEC;
  return fcntl(handle, F_SETFD, updated) != -1;
#endif
}

static bool createPipe(PipeHandle *readHandle, PipeHandle *writeHandle) {
#if defined(_WIN32)
  SECURITY_ATTRIBUTES attributes = {
    .nLength = sizeof(attributes),
    .bInheritHandle = TRUE,
  };
  return CreatePipe(readHandle, writeHandle, &attributes, 0) != 0;
#else
  int descriptors[2];
  if (pipe(descriptors) != 0) {
    return false;
  }
  *readHandle = descriptors[0];
  *writeHandle = descriptors[1];
  return true;
#endif
}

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

  Pipe *this = (Pipe *) self;
  this->read = release(this->read);
  this->write = release(this->write);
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

  if (self->read) {
    $(self->read, close);
    self->read = release(self->read);
  }
}

/**
 * @fn void Pipe::closeWrite(Pipe *self)
 * @memberof Pipe
 */
static void closeWrite(Pipe *self) {

  if (self->write) {
    $(self->write, close);
    self->write = release(self->write);
  }
}

/**
 * @fn Pipe *Pipe::init(Pipe *self, bool readCloseOnExec,
 * bool writeCloseOnExec)
 * @memberof Pipe
 */
static Pipe *init(Pipe *self, bool readCloseOnExec, bool writeCloseOnExec) {

  self = (Pipe *) super(Object, self, init);
  if (!self) {
    return NULL;
  }

  PipeHandle readHandle;
  PipeHandle writeHandle;
  if (!createPipe(&readHandle, &writeHandle)) {
    return release(self);
  }
  if (!setCloseOnExec(readHandle, readCloseOnExec) ||
      !setCloseOnExec(writeHandle, writeCloseOnExec)) {
    closeHandle(readHandle);
    closeHandle(writeHandle);
    return release(self);
  }

  File *readFile = $(alloc(File), initWithHandle, (intptr_t) readHandle,
                     FileReadable, readCloseOnExec);
  if (!readFile) {
    closeHandle(writeHandle);
    return release(self);
  }
  File *writeFile = $(alloc(File), initWithHandle, (intptr_t) writeHandle,
                      FileWritable, writeCloseOnExec);
  if (!writeFile) {
    release(readFile);
    return release(self);
  }

  self->read = readFile;
  self->write = writeFile;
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
