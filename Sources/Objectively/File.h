/*
 * Objectively: Ultra-lightweight object oriented framework for GNU C.
 * Copyright (C) 2014 Jay Dolan <jay@jaydolan.com>
 *
 * This software is provided 'as-is', without any express or implied
 * warranty. In no event will the authors be held liable for any damages
 * arising from the use of this software.
 */

#pragma once

#include <Objectively/FileDescriptor.h>

typedef struct File File;
typedef struct FileInterface FileInterface;

/**
 * @brief File access and opening options.
 */
typedef enum {
  FileReadable = 1u << 0,
  FileWritable = 1u << 1,
  FileAppend = 1u << 2,
  FileCreate = 1u << 3,
  FileTruncate = 1u << 4,
} FileMode;

/**
 * @brief An unbuffered file endpoint.
 * @details A File retains a FileDescriptor and provides I/O capabilities.
 * @extends Object
 * @ingroup FileIO
 */
struct File {

  /**
   * @brief The superclass.
   */
  Object object;

  /**
   * @brief The interface type.
   * @protected
   */
  FileInterface *interface[0];

  /**
   * @brief The backing FileDescriptor.
   * @ownership The File retains this descriptor.
   * @private
   */
  FileDescriptor *descriptor;

  /**
   * @brief Whether writes append to the endpoint.
   * @private
   */
  bool append;

  /**
   * @brief Whether this File supports reading.
   * @private
   */
  bool readable;

  /**
   * @brief Whether this File supports seeking.
   * @private
   */
  bool seekable;

  /**
   * @brief Whether this File supports writing.
   * @private
   */
  bool writable;
};

/**
 * @brief The File interface.
 */
struct FileInterface {

  /**
   * @brief The superclass interface.
   */
  ObjectInterface objectInterface;

  /**
   * @fn void File::close(File *self)
   * @brief Closes this File.
   * @param self The File.
   * @memberof File
   */
  void (*close)(File *self);

  /**
   * @fn File *File::initWithDescriptor(File *self,
   * FileDescriptor *descriptor, FileMode mode)
   * @brief Initializes a File with a FileDescriptor.
   * @param self The File.
   * @param descriptor The descriptor to retain.
   * @param mode The access mode. `FileCreate` and `FileTruncate` are not
   * valid for an existing handle.
   * @return The initialized File, or `NULL` on error.
   * @memberof File
   */
  File *(*initWithDescriptor)(File *self, FileDescriptor *descriptor,
                              FileMode mode);

  /**
   * @fn File *File::initWithPath(File *self, const char *path,
   * FileMode mode)
   * @brief Opens and initializes a File at the specified path.
   * @param self The File.
   * @param path The filesystem path.
   * @param mode The access and opening options.
   * @return The initialized File, or `NULL` on error.
   * @memberof File
   */
  File *(*initWithPath)(File *self, const char *path, FileMode mode);

  /**
   * @fn bool File::isOpen(const File *self)
   * @brief Checks whether this File is open.
   * @param self The File.
   * @return `true` if the native endpoint is open, otherwise `false`.
   * @memberof File
   */
  bool (*isOpen)(const File *self);

  /**
   * @fn bool File::isReadable(const File *self)
   * @brief Checks whether this File supports reading.
   * @param self The File.
   * @return `true` if the File supports reading, otherwise `false`.
   * @memberof File
   */
  bool (*isReadable)(const File *self);

  /**
   * @fn bool File::isSeekable(const File *self)
   * @brief Checks whether this File supports seeking.
   * @param self The File.
   * @return `true` if the File supports seeking, otherwise `false`.
   * @memberof File
   */
  bool (*isSeekable)(const File *self);

  /**
   * @fn bool File::isWritable(const File *self)
   * @brief Checks whether this File supports writing.
   * @param self The File.
   * @return `true` if the File supports writing, otherwise `false`.
   * @memberof File
   */
  bool (*isWritable)(const File *self);

  /**
   * @fn ssize_t File::read(File *self, void *bytes, size_t length)
   * @brief Reads bytes from this File.
   * @param self The File.
   * @param bytes The destination buffer.
   * @param length The destination buffer length.
   * @return The number of bytes read, zero at EOF, or `-1` on error.
   * @memberof File
   */
  ssize_t (*read)(File *self, void *bytes, size_t length);

  /**
   * @fn bool File::seek(File *self, int64_t offset, int whence)
   * @brief Moves the File position.
   * @param self The File.
   * @param offset The signed byte offset.
   * @param whence One of `SEEK_SET`, `SEEK_CUR`, or `SEEK_END`.
   * @return `true` on success, or `false` on error.
   * @memberof File
   */
  bool (*seek)(File *self, int64_t offset, int whence);

  /**
   * @fn int64_t File::tell(const File *self)
   * @brief Returns the current File position.
   * @param self The File.
   * @return The byte position, or `-1` on error.
   * @memberof File
   */
  int64_t (*tell)(const File *self);

  /**
   * @fn ssize_t File::write(File *self, const void *bytes, size_t length)
   * @brief Writes bytes to this File.
   * @param self The File.
   * @param bytes The source buffer.
   * @param length The source buffer length.
   * @return The number of bytes written, or `-1` on error.
   * @memberof File
   */
  ssize_t (*write)(File *self, const void *bytes, size_t length);
};

OBJECTIVELY_EXPORT Class *_File(void);
