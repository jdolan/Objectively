/*
 * Objectively: Ultra-lightweight object oriented framework for GNU C.
 * Copyright (C) 2014 Jay Dolan <jay@jaydolan.com>
 *
 * This software is provided 'as-is', without any express or implied
 * warranty. In no event will the authors be held liable for any damage
 * arising from the use of this software.
 */

#include "Stream.h"

#define _Class _Stream

#pragma mark - Object

/**
 * @see Object::dealloc(Object *)
 */
static void dealloc(Object *self) {

  $((Stream *) self, close);
  super(Object, self, dealloc);
}

#pragma mark - Stream

/**
 * @fn uint32_t Stream::capabilities(const Stream *self)
 * @memberof Stream
 */
static uint32_t capabilities(const Stream *self) {
  return self->capabilities;
}

/**
 * @fn void Stream::close(Stream *self)
 * @memberof Stream
 */
static void closeStream(Stream *self) {
  self->capabilities = 0;
  self->status = StreamStatusClosed;
}

/**
 * @fn bool Stream::flush(Stream *self)
 * @memberof Stream
 */
static bool flushStream(Stream *self) {
  self->status = StreamStatusError;
  return false;
}

/**
 * @fn Stream *Stream::init(Stream *self)
 * @memberof Stream
 */
static Stream *init(Stream *self) {

  self = (Stream *) super(Object, self, init);
  if (self) {
    self->status = StreamStatusReady;
  }

  return self;
}

/**
 * @fn size_t Stream::read(Stream *self, void *bytes, size_t length)
 * @memberof Stream
 */
static size_t readStream(Stream *self, void *bytes, size_t length) {

  (void) bytes;
  (void) length;

  self->status = StreamStatusError;
  return 0;
}

/**
 * @fn StreamStatus Stream::status(const Stream *self)
 * @memberof Stream
 */
static StreamStatus status(const Stream *self) {
  return self->status;
}

/**
 * @fn bool Stream::seek(Stream *self, int64_t offset, int whence)
 * @memberof Stream
 */
static bool seekStream(Stream *self, int64_t offset, int whence) {

  (void) offset;
  (void) whence;

  self->status = StreamStatusError;
  return false;
}

/**
 * @fn int64_t Stream::tell(const Stream *self)
 * @memberof Stream
 */
static int64_t tellStream(const Stream *self) {

  ((Stream *) self)->status = StreamStatusError;
  return -1;
}

/**
 * @fn size_t Stream::write(Stream *self, const void *bytes, size_t length)
 * @memberof Stream
 */
static size_t writeStream(Stream *self, const void *bytes, size_t length) {

  (void) bytes;
  (void) length;

  self->status = StreamStatusError;
  return 0;
}

#pragma mark - Class lifecycle

/**
 * @see Class::initialize(Class *)
 */
static void initialize(Class *clazz) {

  ((ObjectInterface *) clazz->interface)->dealloc = dealloc;

  ((StreamInterface *) clazz->interface)->capabilities = capabilities;
  ((StreamInterface *) clazz->interface)->close = closeStream;
  ((StreamInterface *) clazz->interface)->flush = flushStream;
  ((StreamInterface *) clazz->interface)->init = init;
  ((StreamInterface *) clazz->interface)->read = readStream;
  ((StreamInterface *) clazz->interface)->status = status;
  ((StreamInterface *) clazz->interface)->seek = seekStream;
  ((StreamInterface *) clazz->interface)->tell = tellStream;
  ((StreamInterface *) clazz->interface)->write = writeStream;
}

/**
 * @fn Class *Stream::_Stream(void)
 * @brief The Stream archetype.
 * @return The Stream Class.
 * @memberof Stream
 */
Class *_Stream(void) {
  static Class *clazz;
  static Once once;

  do_once(&once, {
    clazz = _initialize(&(const ClassDef) {
      .name = "Stream",
      .superclass = _Object(),
      .instanceSize = sizeof(Stream),
      .interfaceSize = sizeof(StreamInterface),
      .initialize = initialize,
    });
  });

  return clazz;
}

#undef _Class
