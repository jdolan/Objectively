/*
 * Objectively: Ultra-lightweight object oriented framework for GNU C.
 * Copyright (C) 2014 Jay Dolan <jay@jaydolan.com>
 *
 * This software is provided 'as-is', without any express or implied
 * warranty. In no event will the authors be held liable for any damage
 * arising from the use of this software.
 */

#include <string.h>

#include <check.h>

#include "Objectively.h"

START_TEST(streamCopy) {

  Stream *stream = $(alloc(Stream), init);
  ck_assert_ptr_ne(NULL, stream);
  ck_assert_ptr_eq(NULL, $((Object *) stream, copy));
  release(stream);
} END_TEST

START_TEST(fileStream) {

  const char *path = "Objectively_Stream.test";
  const uint8_t bytes[] = "stream data";

  File *file = $(alloc(File), initWithPath, path, FileReadable | FileWritable | FileCreate | FileTruncate);
  ck_assert_ptr_ne(NULL, file);

  FileStream *stream = $(alloc(FileStream), initWithFile, file);
  ck_assert_ptr_ne(NULL, stream);
  ck_assert_int_eq(StreamReadable | StreamWritable | StreamSeekable, stream->stream.capabilities);
  release(file);

  Data *data = $(alloc(Data), initWithBytes, bytes, sizeof(bytes) - 1);
  ck_assert($(data, writeToStream, (Stream *) stream));
  ck_assert($((Stream *) stream, seek, 0, SEEK_SET));

  Data *read = $(alloc(Data), initWithStream, (Stream *) stream);
  ck_assert_ptr_ne(NULL, read);
  ck_assert($((Object *) data, isEqual, (Object *) read));

  release(read);
  release(data);
  release(stream);
  remove(path);
} END_TEST

START_TEST(fileDescriptor) {

  const char *path = "Objectively_FileDescriptor.test";
  File *owner = $(alloc(File), initWithPath, path,
                  FileReadable | FileWritable | FileCreate | FileTruncate);
  ck_assert_ptr_ne(NULL, owner);
  ck_assert_int_eq(3, $(owner, write, "one", 3));

  FileDescriptor *descriptor = retain(owner->descriptor);
  File *file = $(alloc(File), initWithDescriptor, descriptor, FileReadable);
  ck_assert_ptr_ne(NULL, file);
  ck_assert($(descriptor, isOpen));
  ck_assert($(file, isReadable));

  $(file, close);
  ck_assert($(descriptor, isOpen));

  File *append = $(alloc(File), initWithDescriptor, descriptor,
                   FileWritable | FileAppend);
  ck_assert_ptr_ne(NULL, append);
  ck_assert($(append, seek, 0, SEEK_SET));
  ck_assert_int_eq(3, $(append, write, "two", 3));
  release(append);

  ck_assert($(owner, seek, 0, SEEK_SET));
  char bytes[6];
  ck_assert_int_eq(sizeof(bytes), $(owner, read, bytes, sizeof(bytes)));
  ck_assert_mem_eq("onetwo", bytes, sizeof(bytes));

  release(file);
  release(descriptor);
  release(owner);
  remove(path);
} END_TEST

START_TEST(file) {

  const char *path = "Objectively_File.test";
  File *file = $(alloc(File), initWithPath, path, FileReadable | FileWritable | FileCreate | FileTruncate);
  ck_assert_ptr_ne(NULL, file);

  ck_assert($(file, isOpen));
  ck_assert($(file, isReadable));
  ck_assert($(file, isSeekable));
  ck_assert($(file, isWritable));
  ck_assert_int_eq(4, $(file, write, "test", 4));
  ck_assert($(file, seek, 0, SEEK_SET));

  char bytes[4];
  ck_assert_int_eq(4, $(file, read, bytes, sizeof(bytes)));
  ck_assert_mem_eq("test", bytes, sizeof(bytes));
  ck_assert_int_eq(4, $(file, tell));

  release(file);
  remove(path);
} END_TEST

START_TEST(fileModes) {

  const char *path = "Objectively_FileModes.test";

  File *file = $(alloc(File), initWithPath, path, FileWritable | FileCreate | FileTruncate);
  ck_assert_ptr_ne(NULL, file);
  ck_assert_int_eq(3, $(file, write, "one", 3));
  release(file);

  file = $(alloc(File), initWithPath, path, FileWritable | FileAppend);
  ck_assert_ptr_ne(NULL, file);
  ck_assert_int_eq(3, $(file, write, "two", 3));
  release(file);

  file = $(alloc(File), initWithPath, path, FileReadable);
  ck_assert_ptr_ne(NULL, file);

  char bytes[6];
  ck_assert_int_eq(sizeof(bytes), $(file, read, bytes, sizeof(bytes)));
  ck_assert_mem_eq("onetwo", bytes, sizeof(bytes));

  release(file);
  remove(path);
} END_TEST

START_TEST(pipe) {

  Pipe *pipe = $(alloc(Pipe), init, true, true);
  ck_assert_ptr_ne(NULL, pipe);
  ck_assert($(pipe, isReadable));
  ck_assert($(pipe, isWritable));

  const char *message = "pipe data";
  char bytes[sizeof("pipe data")];
  ck_assert_int_eq(strlen(message), $(pipe->write, write, message, strlen(message)));
  ck_assert_int_eq(strlen(message), $(pipe->read, read, bytes, sizeof(bytes)));
  ck_assert_mem_eq(message, bytes, strlen(message));

  $(pipe, closeWrite);
  ck_assert(!$(pipe, isWritable));
  ck_assert_int_eq(0, $(pipe->read, read, bytes, sizeof(bytes)));

  release(pipe);
} END_TEST

int main(void) {

  TCase *tcase = tcase_create("Stream");
  tcase_add_test(tcase, streamCopy);
  tcase_add_test(tcase, fileStream);
  tcase_add_test(tcase, fileDescriptor);
  tcase_add_test(tcase, file);
  tcase_add_test(tcase, fileModes);
  tcase_add_test(tcase, pipe);

  Suite *suite = suite_create("Stream");
  suite_add_tcase(suite, tcase);

  SRunner *runner = srunner_create(suite);
  srunner_run_all(runner, CK_VERBOSE);
  int failed = srunner_ntests_failed(runner);
  srunner_free(runner);

  return failed;
}
