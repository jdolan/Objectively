/*
 * Objectively: Ultra-lightweight object oriented framework for GNU C.
 * Copyright (C) 2014 Jay Dolan <jay@jaydolan.com>
 *
 * This software is provided 'as-is', without any express or implied
 * warranty. In no event will the authors be held liable for any damage
 * arising from the use of this software.
 */

#include <errno.h>

#include "PipeStream.h"

#if defined(_WIN32)
 #include <Windows.h>
#else
 #include <unistd.h>
#endif

#define _Class _PipeStream

#pragma mark - PipeStream

/**
 * @fn uint32_t PipeStream::capabilities(const Stream *self)
 * @memberof PipeStream
 */
static uint32_t capabilities(const Stream *self) {
  return self->capabilities;
}

/**
 * @fn void PipeStream::close(Stream *self)
 * @memberof PipeStream
 */
static void closeStream(Stream *self) {

  PipeStream *this = (PipeStream *) self;
  if (this->handle != (intptr_t) -1 && this->ownsHandle) {
#if defined(_WIN32)
    CloseHandle((HANDLE) this->handle);
#else
    close((int) this->handle);
#endif
  }

  this->handle = (intptr_t) -1;
  this->stream.capabilities = 0;
  this->stream.status = StreamStatusClosed;
}

/**
 * @fn bool PipeStream::flush(Stream *self)
 * @memberof PipeStream
 */
static bool flushStream(Stream *self) {
  if (self->status == StreamStatusClosed) {
    return false;
  }

  self->status = StreamStatusReady;
  return true;
}

/**
 * @fn PipeStream *PipeStream::initWithHandle(PipeStream *self, intptr_t handle,
 * uint32_t capabilities, bool ownsHandle)
 * @memberof PipeStream
 */
static PipeStream *initWithHandle(PipeStream *self, intptr_t handle,
                                  uint32_t capabilities, bool ownsHandle) {

  self = (PipeStream *) super(Stream, self, init);
  if (self) {
    self->handle = handle;
    self->ownsHandle = ownsHandle;
    self->stream.capabilities = capabilities;
  }

  return self;
}

/**
 * @fn size_t PipeStream::read(Stream *self, void *bytes, size_t length)
 * @memberof PipeStream
 */
static size_t readStream(Stream *self, void *bytes, size_t length) {

  PipeStream *this = (PipeStream *) self;
  if (this->handle == (intptr_t) -1) {
    self->status = StreamStatusClosed;
    return 0;
  }
  if (!length) {
    self->status = StreamStatusReady;
    return 0;
  }
#if defined(_WIN32)
  const DWORD requested = length > UINT32_MAX ? UINT32_MAX : (DWORD) length;
  DWORD count = 0;
  if (ReadFile((HANDLE) this->handle, bytes, requested, &count, NULL)) {
    self->status = count ? StreamStatusReady : StreamStatusEOF;
    return count;
  }

  self->status = GetLastError() == ERROR_BROKEN_PIPE
    ? StreamStatusEOF
    : StreamStatusError;
  return 0;
#else
  ssize_t count;
  do {
    count = read((int) this->handle, bytes, length);
  } while (count < 0 && errno == EINTR);
  if (count > 0) {
    self->status = StreamStatusReady;
    return (size_t) count;
  }
  if (count == 0) {
    self->status = StreamStatusEOF;
    return 0;
  }

  self->status = errno == EAGAIN || errno == EWOULDBLOCK
    ? StreamStatusNotReady
    : StreamStatusError;
  return 0;
#endif
}

/**
 * @fn size_t PipeStream::write(Stream *self, const void *bytes, size_t length)
 * @memberof PipeStream
 */
static size_t writeStream(Stream *self, const void *bytes, size_t length) {

  PipeStream *this = (PipeStream *) self;
  if (this->handle == (intptr_t) -1) {
    self->status = StreamStatusClosed;
    return 0;
  }
#if defined(_WIN32)
  const DWORD requested = length > UINT32_MAX ? UINT32_MAX : (DWORD) length;
  DWORD count = 0;
  if (WriteFile((HANDLE) this->handle, bytes, requested, &count, NULL)) {
    self->status = count == length ? StreamStatusReady : StreamStatusNotReady;
    return count;
  }

  self->status = StreamStatusError;
  return 0;
#else
  ssize_t count;
  do {
    count = write((int) this->handle, bytes, length);
  } while (count < 0 && errno == EINTR);
  if (count >= 0) {
    self->status = count == (ssize_t) length ? StreamStatusReady : StreamStatusNotReady;
    return (size_t) count;
  }

  self->status = errno == EAGAIN || errno == EWOULDBLOCK
    ? StreamStatusNotReady
    : StreamStatusError;
  return 0;
#endif
}

#pragma mark - Class lifecycle

/**
 * @see Class::initialize(Class *)
 */
static void initialize(Class *clazz) {

  StreamInterface *stream = (StreamInterface *) clazz->interface;
  stream->capabilities = capabilities;
  stream->close = closeStream;
  stream->flush = flushStream;
  stream->read = readStream;
  stream->write = writeStream;

  ((PipeStreamInterface *) clazz->interface)->initWithHandle = initWithHandle;
}

/**
 * @fn Class *PipeStream::_PipeStream(void)
 * @brief The PipeStream archetype.
 * @return The PipeStream Class.
 * @memberof PipeStream
 */
Class *_PipeStream(void) {
  static Class *clazz;
  static Once once;

  do_once(&once, {
    clazz = _initialize(&(const ClassDef) {
      .name = "PipeStream",
      .superclass = _Stream(),
      .instanceSize = sizeof(PipeStream),
      .interfaceSize = sizeof(PipeStreamInterface),
      .initialize = initialize,
    });
  });

  return clazz;
}

#undef _Class
