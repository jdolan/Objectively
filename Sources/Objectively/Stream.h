/*
 * Objectively: Ultra-lightweight object oriented framework for GNU C.
 * Copyright (C) 2014 Jay Dolan <jay@jaydolan.com>
 *
 * This software is provided 'as-is', without any express or implied
 * warranty. In no event will the authors be held liable for any damage
 * arising from the use of this software.
 */

#pragma once

#include <Objectively/Object.h>

typedef struct Stream Stream;
typedef struct StreamInterface StreamInterface;

typedef enum {
  /**
   * @brief The most recent operation completed normally.
   */
  StreamStatusReady,

  /**
   * @brief A read reached the end of the stream.
   */
  StreamStatusEOF,

  /**
   * @brief The most recent operation failed.
   */
  StreamStatusError,

  /**
   * @brief The operation transferred fewer bytes than requested because the
   * stream could not complete it immediately.
   */
  StreamStatusNotReady,

  /**
   * @brief The stream has been closed or has no usable endpoint.
   */
  StreamStatusClosed,
} StreamStatus;

typedef enum {
  StreamReadable = 1u << 0,
  StreamWritable = 1u << 1,
  StreamSeekable = 1u << 2,
} StreamCapability;

/**
 * @brief An abstract byte stream.
 * @extends Object
 * @ingroup ByteStreams
 */
struct Stream {

  /**
   * @brief The superclass.
   */
  Object object;

  /**
   * @brief The interface type.
   * @protected
   */
  StreamInterface *interface[0];

  /**
   * @brief The capabilities supported by this stream.
   */
  uint32_t capabilities;

  /**
   * @brief The result of the most recent stream operation.
   * @details A zero or short transfer is meaningful only together with this
   * status. `StreamStatusEOF` identifies end of input,
   * `StreamStatusError` identifies an I/O failure, `StreamStatusNotReady`
   * identifies an incomplete non-blocking transfer, and
   * `StreamStatusClosed` identifies a closed stream.
   */
  StreamStatus status;
};

struct StreamInterface {

  /**
   * @brief The superclass interface.
   */
  ObjectInterface objectInterface;

  /**
   * @fn void Stream::close(Stream *self)
   * @brief Closes this stream.
   * @param self The Stream.
   * @remarks Closing a stream is idempotent. Subsequent operations report
   * `StreamStatusClosed`.
   * @memberof Stream
   */
  void (*close)(Stream *self);

  /**
   * @fn bool Stream::flush(Stream *self)
   * @brief Flushes buffered output.
   * @param self The Stream.
   * @return `true` on success, or `false` on error.
   * @memberof Stream
   */
  bool (*flush)(Stream *self);

  /**
   * @fn Stream *Stream::init(Stream *self)
   * @brief Initializes this Stream.
   * @param self The Stream.
   * @return The initialized Stream, or `NULL` on error.
   * @memberof Stream
   */
  Stream *(*init)(Stream *self);

  /**
   * @fn size_t Stream::read(Stream *self, void *bytes, size_t length)
   * @brief Reads up to `length` bytes from this stream.
   * @param self The Stream.
   * @param bytes The destination buffer.
   * @param length The maximum number of bytes to read.
   * @return The number of bytes read.
   * @remarks A short or zero transfer must be interpreted with `status`.
   * Implementations may block until data is available; non-blocking
   * implementations report an incomplete transfer with
   * `StreamStatusNotReady`.
   * @memberof Stream
   */
  size_t (*read)(Stream *self, void *bytes, size_t length);

  /**
   * @fn bool Stream::seek(Stream *self, int64_t offset, int whence)
   * @brief Moves the stream position.
   * @param self The Stream.
   * @param offset The signed byte offset.
   * @param whence One of `SEEK_SET`, `SEEK_CUR`, or `SEEK_END`.
   * @return `true` on success, or `false` on error.
   * @memberof Stream
   */
  bool (*seek)(Stream *self, int64_t offset, int whence);

  /**
   * @fn int64_t Stream::tell(const Stream *self)
   * @brief Returns the current stream position.
   * @param self The Stream.
   * @return The byte position, or `-1` on error.
   * @memberof Stream
   */
  int64_t (*tell)(const Stream *self);

  /**
   * @fn size_t Stream::write(Stream *self, const void *bytes, size_t length)
   * @brief Writes up to `length` bytes to this stream.
   * @param self The Stream.
   * @param bytes The source buffer.
   * @param length The number of bytes to write.
   * @return The number of bytes written.
   * @remarks A short or zero transfer must be interpreted with `status`.
   * Implementations may block until space is available; non-blocking
   * implementations report an incomplete transfer with
   * `StreamStatusNotReady`.
   * @memberof Stream
   */
  size_t (*write)(Stream *self, const void *bytes, size_t length);
};

OBJECTIVELY_EXPORT Class *_Stream(void);
