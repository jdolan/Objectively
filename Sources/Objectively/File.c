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
#include "File.h"

#if defined(_WIN32)
 #include <Windows.h>
#else
 #include <fcntl.h>
 #include <unistd.h>
#endif

#define _Class _File

#pragma mark - File

static bool isSeekableDescriptor(const FileDescriptor *descriptor) {

  if (!descriptor || !$(descriptor, isOpen)) {
    return false;
  }

#if defined(_WIN32)
  return GetFileType(descriptor->handle) == FILE_TYPE_DISK;
#else
  return lseek(descriptor->handle, 0, SEEK_CUR) != (off_t) -1;
#endif
}

static bool isValidMode(FileMode mode) {

  const unsigned known = FileReadable | FileWritable | FileAppend |
                         FileCreate | FileTruncate;
  const unsigned access = FileReadable | FileWritable;
  const unsigned opening = FileAppend | FileCreate | FileTruncate;
  const unsigned value = (unsigned) mode;

  return (value & access) && !(value & ~known) &&
         (!(value & opening) || (value & FileWritable));
}

#if defined(_WIN32)

static FileHandle openPath(const char *path, FileMode mode) {

  DWORD access = 0;
  if (mode & FileReadable) {
    access |= GENERIC_READ;
  }
  if (mode & FileWritable) {
    access |= mode & FileAppend ? FILE_APPEND_DATA : GENERIC_WRITE;
  }

  DWORD creation = OPEN_EXISTING;
  if (mode & FileTruncate) {
    creation = (mode & FileCreate) ? CREATE_ALWAYS : TRUNCATE_EXISTING;
  } else if (mode & FileCreate) {
    creation = OPEN_ALWAYS;
  }

  const HANDLE handle = CreateFileA(path, access,
                                     FILE_SHARE_READ | FILE_SHARE_WRITE |
                                     FILE_SHARE_DELETE, NULL, creation,
                                     FILE_ATTRIBUTE_NORMAL, NULL);
  return handle == INVALID_HANDLE_VALUE ? NULL : handle;
}

#else

static FileHandle openPath(const char *path, FileMode mode) {

  int flags;
  if ((mode & (FileReadable | FileWritable)) == (FileReadable | FileWritable)) {
    flags = O_RDWR;
  } else if (mode & FileReadable) {
    flags = O_RDONLY;
  } else {
    flags = O_WRONLY;
  }

  if (mode & FileCreate) {
    flags |= O_CREAT;
  }
  if (mode & FileTruncate) {
    flags |= O_TRUNC;
  }
  if (mode & FileAppend) {
    flags |= O_APPEND;
  }
#if defined(O_CLOEXEC)
  flags |= O_CLOEXEC;
#endif

  const int handle = open(path, flags, 0666);
  return handle;
}

#endif

#pragma mark - Object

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

  File *this = (File *) self;

  $((File *) this, close);

  super(Object, self, dealloc);
}

#pragma mark - File

/**
 * @fn void File::close(File *self)
 * @memberof File
 */
static void closeFile(File *self) {

  self->descriptor = release(self->descriptor);
  self->append = false;
  self->readable = false;
  self->seekable = false;
  self->writable = false;
}

/**
 * @fn File *File::initWithDescriptor(File *self,
 * FileDescriptor *descriptor, FileMode mode)
 * @memberof File
 */
static File *initWithDescriptor(File *self, FileDescriptor *descriptor,
                                FileMode mode) {

  self->descriptor = NULL;
  self->append = false;
  self->readable = false;
  self->seekable = false;
  self->writable = false;

  if (!descriptor || !$(descriptor, isOpen) || !isValidMode(mode) ||
      (mode & (FileCreate | FileTruncate))) {
    return release(self);
  }

  self = (File *) super(Object, self, init);
  if (!self) {
    return NULL;
  }

  self->descriptor = retain(descriptor);
  self->append = mode & FileAppend;
  self->readable = mode & FileReadable;
  self->seekable = isSeekableDescriptor(descriptor);
  self->writable = mode & FileWritable;
#if !defined(_WIN32)
  if (self->append) {
    const int flags = $(descriptor, fcntl, F_GETFL, 0);
    if (flags == -1 || $(descriptor, fcntl, F_SETFL, flags | O_APPEND) == -1) {
      return release(self);
    }
  }
#endif

  return self;
}

/**
 * @fn File *File::initWithPath(File *self, const char *path,
 * FileMode mode)
 * @memberof File
 */
static File *initWithPath(File *self, const char *path, FileMode mode) {

  assert(path);
  self->descriptor = NULL;
  self->append = false;
  self->readable = false;
  self->seekable = false;
  self->writable = false;

  if (!isValidMode(mode)) {
    return release(self);
  }

  const FileHandle handle = openPath(path, mode);
  FileDescriptor *descriptor = $(alloc(FileDescriptor), initWithHandle, handle, true);
  if (!descriptor) {
    return release(self);
  }

  self = $(self, initWithDescriptor, descriptor,
           (FileMode) (mode & (FileReadable | FileWritable | FileAppend)));
  release(descriptor);
  return self;
}

/**
 * @fn bool File::isOpen(const File *self)
 * @memberof File
 */
static bool isOpen(const File *self) {
  return self->descriptor && $(self->descriptor, isOpen);
}

/**
 * @fn bool File::isReadable(const File *self)
 * @memberof File
 */
static bool isReadable(const File *self) {
  return $(self, isOpen) && self->readable;
}

/**
 * @fn bool File::isSeekable(const File *self)
 * @memberof File
 */
static bool isSeekable(const File *self) {
  return $(self, isOpen) && self->seekable;
}

/**
 * @fn bool File::isWritable(const File *self)
 * @memberof File
 */
static bool isWritable(const File *self) {
  return $(self, isOpen) && self->writable;
}

/**
 * @fn ssize_t File::read(File *self, void *bytes, size_t length)
 * @memberof File
 */
static ssize_t readFile(File *self, void *bytes, size_t length) {

  if (!$(self, isReadable)) {
    errno = EBADF;
    return -1;
  }

#if defined(_WIN32)
  const DWORD requested = length > UINT32_MAX ? UINT32_MAX : (DWORD) length;
  DWORD count = 0;
  if (ReadFile(self->descriptor->handle, bytes, requested, &count, NULL)) {
    return (ssize_t) count;
  }
  if (GetLastError() == ERROR_BROKEN_PIPE) {
    return 0;
  }
  errno = EIO;
  return -1;
#else
  return read(self->descriptor->handle, bytes, length);
#endif
}

/**
 * @fn bool File::seek(File *self, int64_t offset, int whence)
 * @memberof File
 */
static bool seekFile(File *self, int64_t offset, int whence) {

  if (!$(self, isSeekable)) {
    errno = ESPIPE;
    return false;
  }

#if defined(_WIN32)
  LARGE_INTEGER distance = { .QuadPart = offset };
  DWORD origin = whence == SEEK_SET ? FILE_BEGIN :
                 whence == SEEK_END ? FILE_END : FILE_CURRENT;
  return SetFilePointerEx(self->descriptor->handle,
                          distance, NULL, origin) != 0;
#else
  return lseek(self->descriptor->handle, (off_t) offset, whence) != (off_t) -1;
#endif
}

/**
 * @fn int64_t File::tell(const File *self)
 * @memberof File
 */
static int64_t tellFile(const File *self) {

  if (!$(self, isSeekable)) {
    errno = ESPIPE;
    return -1;
  }

#if defined(_WIN32)
  LARGE_INTEGER zero = { .QuadPart = 0 };
  LARGE_INTEGER position;
  if (!SetFilePointerEx(self->descriptor->handle,
                        zero, &position, FILE_CURRENT)) {
    return -1;
  }
  return position.QuadPart;
#else
  return lseek(self->descriptor->handle, 0, SEEK_CUR);
#endif
}

/**
 * @fn ssize_t File::write(File *self, const void *bytes, size_t length)
 * @memberof File
 */
static ssize_t writeFile(File *self, const void *bytes, size_t length) {

  if (!$(self, isWritable)) {
    errno = EBADF;
    return -1;
  }

#if defined(_WIN32)
  const DWORD requested = length > UINT32_MAX ? UINT32_MAX : (DWORD) length;
  DWORD count = 0;
  OVERLAPPED overlapped = { 0 };
  if (self->append) {
    overlapped.Offset = UINT32_MAX;
    overlapped.OffsetHigh = UINT32_MAX;
  }
  if (WriteFile(self->descriptor->handle, bytes, requested, &count,
               self->append ? &overlapped : NULL)) {
    return (ssize_t) count;
  }
  errno = EIO;
  return -1;
#else
  return write(self->descriptor->handle, bytes, length);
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

  FileInterface *file = (FileInterface *) clazz->interface;
  file->close = closeFile;
  file->initWithDescriptor = initWithDescriptor;
  file->initWithPath = initWithPath;
  file->isOpen = isOpen;
  file->isReadable = isReadable;
  file->isSeekable = isSeekable;
  file->isWritable = isWritable;
  file->read = readFile;
  file->seek = seekFile;
  file->tell = tellFile;
  file->write = writeFile;
}

/**
 * @fn Class *File::_File(void)
 * @brief The File archetype.
 * @return The File Class.
 * @memberof File
 */
Class *_File(void) {
  static Class *clazz;
  static Once once;

  do_once(&once, {
    clazz = _initialize(&(const ClassDef) {
      .name = "File",
      .superclass = _Object(),
      .instanceSize = sizeof(File),
      .interfaceSize = sizeof(FileInterface),
      .initialize = initialize,
    });
  });

  return clazz;
}

#undef _Class
