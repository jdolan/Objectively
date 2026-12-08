/*
 * Objectively: Ultra-lightweight object oriented framework for GNU C.
 * Copyright (C) 2014 Jay Dolan <jay@jaydolan.com>
 *
 * This software is provided 'as-is', without any express or implied
 * warranty. In no event will the authors be held liable for any damage
 * arising from the use of this software.
 */

#pragma once

#include <Objectively/File.h>
#include <Objectively/Stream.h>

/**
 * @file
 * @brief A Stream adapter for a pipe endpoint.
 */

typedef struct PipeStream PipeStream;
typedef struct PipeStreamInterface PipeStreamInterface;

/**
 * @brief A Stream backed by one unbuffered pipe endpoint.
 * @details PipeStream translates File I/O results into Stream status values
 * and capabilities. Pipe endpoints are not seekable. Closing the stream
 * closes its File.
 * @extends Stream
 * @ingroup ByteStreams
 */
struct PipeStream {

  /**
   * @brief The superclass.
   */
  Stream stream;

  /**
   * @brief The interface type.
   * @protected
   */
  PipeStreamInterface *interface[0];

  /**
   * @brief The backing pipe endpoint.
   * @ownership The PipeStream retains this File.
   */
  File *file;
};

/**
 * @brief The PipeStream interface.
 */
struct PipeStreamInterface {

  /**
   * @brief The superclass interface.
   */
  StreamInterface streamInterface;

  /**
   * @fn PipeStream *PipeStream::initWithFile(PipeStream *self, File *file)
   * @brief Initializes this PipeStream with a pipe endpoint.
   * @param self The PipeStream.
   * @param file A readable or writable pipe endpoint.
   * @remarks The PipeStream retains the File and closes it when the stream is
   * closed.
   * @return The initialized PipeStream, or `NULL` on error.
   * @memberof PipeStream
   */
  PipeStream *(*initWithFile)(PipeStream *self, File *file);
};

/**
 * @fn Class *PipeStream::_PipeStream(void)
 * @brief The PipeStream archetype.
 * @return The PipeStream Class.
 * @memberof PipeStream
 */
OBJECTIVELY_EXPORT Class *_PipeStream(void);
