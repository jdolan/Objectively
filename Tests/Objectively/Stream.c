/*
 * Objectively: Ultra-lightweight object oriented framework for GNU C.
 * Copyright (C) 2014 Jay Dolan <jay@jaydolan.com>
 *
 * This software is provided 'as-is', without any express or implied
 * warranty. In no event will the authors be held liable for any damage
 * arising from the use of this software.
 */

#include <stdio.h>
#include <string.h>

#include <check.h>

#include "Objectively.h"

START_TEST(file_stream) {

  const char *path = "Objectively_Stream.test";
  const uint8_t bytes[] = "stream data";

  FileStream *stream = $(alloc(FileStream), initWithPath, path, "w+b");
  ck_assert_ptr_ne(NULL, stream);
  ck_assert_int_eq(StreamReadable | StreamWritable | StreamSeekable,
                   $((Stream *) stream, capabilities));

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

START_TEST(borrowed_file) {

  FILE *file = tmpfile();
  ck_assert_ptr_ne(NULL, file);

  FileStream *stream = $(alloc(FileStream), initWithFile, file, false, StreamWritable);
  ck_assert_ptr_ne(NULL, stream);
  ck_assert_int_eq(4, $((Stream *) stream, write, (const uint8_t *) "test", 4));
  ck_assert($((Stream *) stream, flush));
  release(stream);

  ck_assert_int_eq(0, fseek(file, 0, SEEK_SET));
  ck_assert_int_eq('t', fgetc(file));
  fclose(file);
} END_TEST

int main(void) {

  TCase *tcase = tcase_create("Stream");
  tcase_add_test(tcase, file_stream);
  tcase_add_test(tcase, borrowed_file);

  Suite *suite = suite_create("Stream");
  suite_add_tcase(suite, tcase);

  SRunner *runner = srunner_create(suite);
  srunner_run_all(runner, CK_VERBOSE);
  int failed = srunner_ntests_failed(runner);
  srunner_free(runner);

  return failed;
}
