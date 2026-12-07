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

#include "PipeStream.h"

#define _Class _PipeStream

#pragma mark - PipeStream

/**
 * @fn void PipeStream::close(Stream *self)
 * @memberof PipeStream
 */
static void closeStream(Stream *self) {

  PipeStream *this = (PipeStream *) self;
  if (this->file) {
    $(this->file, close);
  }
  this->file = release(this->file);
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
 * @fn PipeStream *PipeStream::initWithFile(PipeStream *self, File *file)
 * @memberof PipeStream
 */
static PipeStream *initWithFile(PipeStream *self, File *file) {

  assert(file);
  self = (PipeStream *) super(Stream, self, init);
  if (self) {
    self->file = retain(file);
    if ($(file, isReadable)) {
      self->stream.capabilities |= StreamReadable;
    }
    if ($(file, isWritable)) {
      self->stream.capabilities |= StreamWritable;
    }
  }

  return self;
}

/**
 * @fn size_t PipeStream::read(Stream *self, void *bytes, size_t length)
 * @memberof PipeStream
 */
static size_t readStream(Stream *self, void *bytes, size_t length) {

  PipeStream *this = (PipeStream *) self;
  if (!this->file || !$(this->file, isReadable)) {
    self->status = StreamStatusClosed;
    return 0;
  }
  if (!length) {
    self->status = StreamStatusReady;
    return 0;
  }

  ssize_t count;
  do {
    count = $(this->file, read, bytes, length);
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
}

/**
 * @fn size_t PipeStream::write(Stream *self, const void *bytes, size_t length)
 * @memberof PipeStream
 */
static size_t writeStream(Stream *self, const void *bytes, size_t length) {

  PipeStream *this = (PipeStream *) self;
  if (!this->file || !$(this->file, isWritable)) {
    self->status = StreamStatusClosed;
    return 0;
  }

  ssize_t count;
  do {
    count = $(this->file, write, bytes, length);
  } while (count < 0 && errno == EINTR);
  if (count >= 0) {
    self->status = count == (ssize_t) length ? StreamStatusReady : StreamStatusNotReady;
    return (size_t) count;
  }

  self->status = errno == EAGAIN || errno == EWOULDBLOCK
    ? StreamStatusNotReady
    : StreamStatusError;
  return 0;
}

#pragma mark - Class lifecycle

/**
 * @see Class::initialize(Class *)
 */
static void initialize(Class *clazz) {

  StreamInterface *stream = (StreamInterface *) clazz->interface;
  stream->close = closeStream;
  stream->flush = flushStream;
  stream->read = readStream;
  stream->write = writeStream;

  ((PipeStreamInterface *) clazz->interface)->initWithFile = initWithFile;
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
