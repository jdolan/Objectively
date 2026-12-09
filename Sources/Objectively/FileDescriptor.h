/*
 * Objectively: Ultra-lightweight object oriented framework for GNU C.
 * Copyright (C) 2014 Jay Dolan <jay@jaydolan.com>
 *
 * This software is provided 'as-is', without any express or implied
 * warranty. In no event will the authors be held liable for any damages
 * arising from the use of this software.
 */

#pragma once

#include <Objectively/Object.h>

typedef struct FileDescriptor FileDescriptor;
typedef struct FileDescriptorInterface FileDescriptorInterface;

/**
 * @defgroup FileIO File I/O
 * @brief Operating system file descriptors, files, and pipes.
 */

/**
 * @brief The native operating system file handle type.
 */
#if defined(_WIN32)
typedef void *FileHandle;
#else
typedef int FileHandle;
#endif

/**
 * @brief An owning operating system file descriptor or handle.
 * @details FileDescriptor closes its native endpoint when the last reference
 * is released.
 * @extends Object
 * @ingroup FileIO
 */
struct FileDescriptor {

  /**
   * @brief The superclass.
   */
  Object object;

  /**
   * @brief The interface type.
   * @protected
   */
  FileDescriptorInterface *interface[0];

  /**
   * @brief The native file descriptor or handle.
   * @private
   */
  FileHandle handle;
};

/**
 * @brief The FileDescriptor interface.
 */
struct FileDescriptorInterface {

  /**
   * @brief The superclass interface.
   */
  ObjectInterface objectInterface;

  /**
   * @fn void FileDescriptor::close(FileDescriptor *self)
   * @brief Closes this descriptor.
   * @param self The FileDescriptor.
   * @remarks Closing a descriptor is idempotent.
   * @memberof FileDescriptor
   */
  void (*close)(FileDescriptor *self);

  /**
   * @fn int FileDescriptor::fcntl(FileDescriptor *self, int command, int argument)
   * @brief Performs a native descriptor control operation.
   * @param self The FileDescriptor.
   * @param command The platform descriptor command.
   * @param argument The command argument, when required.
   * @return The native result, or `-1` on error.
   * @remarks This method maps to `fcntl` on POSIX and is unsupported on
   * Windows. It is intended for descriptor flags such as `F_GETFD`,
   * `F_SETFD`, and `F_GETFL`.
   * @memberof FileDescriptor
   */
  int (*fcntl)(FileDescriptor *self, int command, int argument);

  /**
   * @fn FileDescriptor *FileDescriptor::initWithHandle(FileDescriptor *self, FileHandle handle)
   * @brief Initializes a FileDescriptor, taking ownership of a native endpoint.
   * @param self The FileDescriptor.
   * @param handle The native file descriptor or handle.
   * @remarks Whether child processes inherit the endpoint is left unchanged.
   * File and Pipe create their endpoints non-inheritable.
   * @return The initialized FileDescriptor, or `NULL` on error.
   * @memberof FileDescriptor
   */
  FileDescriptor *(*initWithHandle)(FileDescriptor *self, FileHandle handle);

  /**
   * @fn bool FileDescriptor::isOpen(const FileDescriptor *self)
   * @brief Checks whether this descriptor is open.
   * @param self The FileDescriptor.
   * @return `true` if the native endpoint is open, otherwise `false`.
   * @memberof FileDescriptor
   */
  bool (*isOpen)(const FileDescriptor *self);
};

OBJECTIVELY_EXPORT Class *_FileDescriptor(void);
