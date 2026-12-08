/*
 * Objectively: Ultra-lightweight object oriented framework for GNU C.
 * Copyright (C) 2014 Jay Dolan <jay@jaydolan.com>
 *
 * This software is provided 'as-is', without any express or implied
 * warranty. In no event will the authors be held liable for any damages
 * arising from the use of this software.
 */

#include <assert.h>
#include <errno.h>

#if defined(_WIN32)
#include <Windows.h>
#else
#include <fcntl.h>
#include <unistd.h>
#endif

#include "FileDescriptor.h"

#define _Class _FileDescriptor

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

  $((FileDescriptor *) self, close);

  super(Object, self, dealloc);
}

#pragma mark - FileDescriptor

/**
 * @fn void FileDescriptor::close(FileDescriptor *self)
 * @memberof FileDescriptor
 */
static void closeDescriptor(FileDescriptor *self) {

#if defined(_WIN32)
  if ($(self, isOpen)) {
    CloseHandle(self->handle);
  }
  self->handle = NULL;
#else
  if ($(self, isOpen)) {
    close(self->handle);
  }
  self->handle = -1;
#endif
}

/**
 * @fn int FileDescriptor::fcntl(FileDescriptor *self, int command, int argument)
 * @memberof FileDescriptor
 */
static int fcntlDescriptor(FileDescriptor *self, int command, int argument) {

  if (!$(self, isOpen)) {
    errno = EBADF;
    return -1;
  }

#if defined(_WIN32)
  (void) command;
  (void) argument;
  errno = EINVAL;
  return -1;
#else
  return fcntl(self->handle, command, argument);
#endif
}

/**
 * @fn FileDescriptor *FileDescriptor::initWithHandle(FileDescriptor *self, FileHandle handle, bool closeOnExec)
 * @memberof FileDescriptor
 */
static FileDescriptor *initWithHandle(FileDescriptor *self, FileHandle handle, bool closeOnExec) {

  self = (FileDescriptor *) super(Object, self, init);
  if (self) {

    self->handle = handle;
    if (!$(self, isOpen)) {
      return release(self);
    }

    if (closeOnExec) {
#if defined(_WIN32)
      if (!SetHandleInformation(self->handle, HANDLE_FLAG_INHERIT, 0)) {
        return release(self);
      }
#else
      const int flags = $(self, fcntl, F_GETFD, 0);
      if (flags == -1 || $(self, fcntl, F_SETFD, flags | FD_CLOEXEC) == -1) {
        return release(self);
      }
#endif
    }
  }

  return self;
}

/**
 * @fn bool FileDescriptor::isOpen(const FileDescriptor *self)
 * @memberof FileDescriptor
 */
static bool isOpen(const FileDescriptor *self) {
#if defined(_WIN32)
  return self->handle != NULL && self->handle != INVALID_HANDLE_VALUE;
#else
  return self->handle != -1;
#endif
}

#pragma mark - Class lifecycle

/**
 * @see Class::initialize(Class *)
 */
static void initialize(Class *clazz) {

  ObjectInterface *object = (ObjectInterface *) clazz->interface;
  object->copy = copy;
  object->dealloc = dealloc;

  FileDescriptorInterface *descriptor = (FileDescriptorInterface *) clazz->interface;
  descriptor->close = closeDescriptor;
  descriptor->fcntl = fcntlDescriptor;
  descriptor->initWithHandle = initWithHandle;
  descriptor->isOpen = isOpen;
}

/**
 * @fn Class *FileDescriptor::_FileDescriptor(void)
 * @brief The FileDescriptor archetype.
 * @return The FileDescriptor Class.
 * @memberof FileDescriptor
 */
Class *_FileDescriptor(void) {
  static Class *clazz;
  static Once once;

  do_once(&once, {
    clazz = _initialize(&(const ClassDef) {
      .name = "FileDescriptor",
      .superclass = _Object(),
      .instanceSize = sizeof(FileDescriptor),
      .interfaceSize = sizeof(FileDescriptorInterface),
      .initialize = initialize,
    });
  });

  return clazz;
}

#undef _Class
