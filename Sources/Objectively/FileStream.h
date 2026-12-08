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
 * @brief A Stream adapter for File.
 */

typedef struct FileStream FileStream;
typedef struct FileStreamInterface FileStreamInterface;

/**
 * @brief A Stream backed by an unbuffered File.
 * @details FileStream translates File I/O results into Stream status values
 * and capabilities. Closing the stream closes its File.
 * @extends Stream
 * @ingroup ByteStreams
 */
struct FileStream {

  /**
   * @brief The superclass.
   */
  Stream stream;

  /**
   * @brief The interface type.
   * @protected
   */
  FileStreamInterface *interface[0];

  /**
   * @brief The backing File.
   * @ownership The FileStream retains this File.
   */
  File *file;
};

/**
 * @brief The FileStream interface.
 */
struct FileStreamInterface {

  /**
   * @brief The superclass interface.
   */
  StreamInterface streamInterface;

  /**
   * @fn FileStream *FileStream::initWithFile(FileStream *self, File *file)
   * @brief Initializes this FileStream with a File.
   * @param self The FileStream.
   * @param file The backing File.
   * @remarks The FileStream retains the File and closes it when the stream is
   * closed.
   * @return The initialized FileStream, or `NULL` on error.
   * @memberof FileStream
   */
  FileStream *(*initWithFile)(FileStream *self, File *file);

  /**
   * @fn FileStream *FileStream::initWithPath(FileStream *self,
   * const char *path, FileMode mode)
   * @brief Opens and initializes this FileStream at the specified path.
   * @param self The FileStream.
   * @param path The filesystem path.
   * @param mode The access and opening options.
   * @return The initialized FileStream, or `NULL` on error.
   * @memberof FileStream
   */
  FileStream *(*initWithPath)(FileStream *self, const char *path, FileMode mode);
};

/**
 * @fn Class *FileStream::_FileStream(void)
 * @brief The FileStream archetype.
 * @return The FileStream Class.
 * @memberof FileStream
 */
OBJECTIVELY_EXPORT Class *_FileStream(void);
