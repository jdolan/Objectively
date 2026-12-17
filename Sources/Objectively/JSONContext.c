/*
 * Objectively: Ultra-lightweight object oriented framework for GNU C.
 * Copyright (C) 2014 Jay Dolan <jay@jaydolan.com>
 *
 * This software is provided 'as-is', without any express or implied
 * warranty. In no event will the authors be held liable for any damages
 * arising from the use of this software.
 *
 * Permission is granted to anyone to use this software for any purpose,
 * including commercial applications, and to alter it and redistribute it
 * freely, subject to the following restrictions:
 *
 * 1. The origin of this software must not be misrepresented; you must not
 * claim that you wrote the original software. If you use this software
 * in a product, an acknowledgment in the product documentation would be
 * appreciated but is not required.
 *
 * 2. Altered source versions must be plainly marked as such, and must not be
 * misrepresented as being the original software.
 *
 * 3. This notice may not be removed or altered from any source distribution.
 */

#include <assert.h>
#include <ctype.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "Boole.h"
#include "JSONContext.h"
#include "Array.h"
#include "Data.h"
#include "Dictionary.h"
#include "Null.h"
#include "Number.h"
#include "String.h"

#define _Class _JSONContext

#pragma mark - Object

/**
 * @see Object::dealloc(Object *)
 */
static void dealloc(Object *self) {

  JSONContext *this = (JSONContext *) self;

  release(this->errors);

  super(Object, self, dealloc);
}

#pragma mark - Writer

/**
 * @brief Records an error on the context.
 * @param self The JSONContext; may be NULL (no-op).
 * @param code A JSON_ERROR_* code.
 * @param key The JSON key associated with the error, or NULL.
 * @param description A human-readable description.
 */
static void addError(JSONContext *self, int code, const char *key, const char *description) {

  if (!self) {
    return;
  }

  if (!self->errors) {
    self->errors = $(alloc(Array), init);
  }

  String *domain = $$(String, stringWithCharacters, "JSONContext");
  String *message;
  if (key) {
    message = $(alloc(String), initWithFormat, "%s: %s", key, description);
  } else {
    message = $$(String, stringWithCharacters, description);
  }

  Error *error = $(alloc(Error), initWithDomain, domain, code, message);
  $(self->errors, addObject, error);

  release(domain);
  release(message);
  release(error);
}

/**
 * @brief Internal state for JSON text generation.
 */
typedef struct {
  Data *data;
  int options;
  size_t depth;
} JSONWriter;

static void writeElement(JSONWriter *writer, const ident obj);

/**
 * @brief Writes `null` to `writer`.
 */
static void writeNull(JSONWriter *writer, const Null *null) {

  $(writer->data, appendBytes, (uint8_t *) "null", 4);
}

/**
 * @brief Writes a JSON boolean to `writer`.
 */
static void writeBoole(JSONWriter *writer, const Boole *boolean) {

  if (boolean->value) {
    $(writer->data, appendBytes, (uint8_t *) "true", 4);
  } else {
    $(writer->data, appendBytes, (uint8_t *) "false", 5);
  }
}

/**
 * @brief Writes a JSON-escaped string to `writer`.
 */
static void writeString(JSONWriter *writer, const String *string) {

  $(writer->data, appendBytes, (uint8_t *) "\"", 1);

  const char *s = string->chars;
  const char *end = s + string->length;
  while (s < end) {
    const unsigned char c = (unsigned char) *s++;
    switch (c) {
      case '"':  $(writer->data, appendBytes, (uint8_t *) "\\\"", 2); break;
      case '\\': $(writer->data, appendBytes, (uint8_t *) "\\\\", 2); break;
      case '\b': $(writer->data, appendBytes, (uint8_t *) "\\b",  2); break;
      case '\f': $(writer->data, appendBytes, (uint8_t *) "\\f",  2); break;
      case '\n': $(writer->data, appendBytes, (uint8_t *) "\\n",  2); break;
      case '\r': $(writer->data, appendBytes, (uint8_t *) "\\r",  2); break;
      case '\t': $(writer->data, appendBytes, (uint8_t *) "\\t",  2); break;
      default:
        if (c < 0x20) {
          char seq[7];
          snprintf(seq, sizeof(seq), "\\u%04x", c);
          $(writer->data, appendBytes, (uint8_t *) seq, 6);
        } else {
          $(writer->data, appendBytes, (uint8_t *) &c, 1);
        }
        break;
    }
  }

  $(writer->data, appendBytes, (uint8_t *) "\"", 1);
}

/**
 * @brief Writes a JSON number to `writer`.
 */
static void writeNumber(JSONWriter *writer, const Number *number) {

  // Use enough significant digits to preserve 32-bit epoch seconds and other
  // large integers exactly when round-tripping through JSON.
  String *string = $(alloc(String), initWithFormat, "%.17g", number->value);
  $(writer->data, appendBytes, (uint8_t *) string->chars, string->length);
  release(string);
}

/**
 * @brief Writes a JSON object key label to `writer`.
 */
static void writeLabel(JSONWriter *writer, const String *label) {

  writeString(writer, label);
  $(writer->data, appendBytes, (uint8_t *) ": ", 2);
}

/**
 * @brief Writes pretty-print indentation to `writer`, if enabled.
 */
static void writePretty(JSONWriter *writer) {

  if (writer->options & JSON_WRITE_PRETTY) {
    $(writer->data, appendBytes, (uint8_t *) "\n", 1);
    for (size_t i = 0; i < writer->depth; i++) {
      $(writer->data, appendBytes, (uint8_t *) "  ", 2);
    }
  }
}

/**
 * @brief Writes a JSON object (Dictionary) to `writer`.
 */
static void writeObject(JSONWriter *writer, const Dictionary *object) {

  $(writer->data, appendBytes, (uint8_t *) "{", 1);
  writer->depth++;

  Array *keys = $(object, allKeys);
  if (writer->options & JSON_WRITE_SORTED) {
    Array *sorted = $(keys, sortedArray, StringCompare);
    release(keys);
    keys = sorted;
  }

  for (size_t i = 0; i < keys->count; i++) {

    writePretty(writer);

    const ident key = $(keys, objectAtIndex, i);
    writeLabel(writer, (String *) key);

    const ident obj = $(object, objectForKey, key);
    writeElement(writer, obj);

    if (i < keys->count - 1) {
      $(writer->data, appendBytes, (uint8_t *) ",", 1);
    }
  }

  release(keys);

  writer->depth--;
  writePretty(writer);

  $(writer->data, appendBytes, (uint8_t *) "}", 1);
}

/**
 * @brief Writes a JSON array to `writer`.
 */
static void writeArray(JSONWriter *writer, const Array *array) {

  $(writer->data, appendBytes, (uint8_t *) "[", 1);
  writer->depth++;

  for (size_t i = 0; i < array->count; i++) {

    writePretty(writer);
    writeElement(writer, $(array, objectAtIndex, i));

    if (i < array->count - 1) {
      $(writer->data, appendBytes, (uint8_t *) ",", 1);
    }
  }

  writer->depth--;
  writePretty(writer);

  $(writer->data, appendBytes, (uint8_t *) "]", 1);
}

/**
 * @brief Writes any JSON element to `writer`.
 */
static void writeElement(JSONWriter *writer, const ident obj) {

  const Object *object = cast(Object, obj);
  if (object) {
    if ($(object, isKindOfClass, _Dictionary())) {
      writeObject(writer, (const Dictionary *) object);
    } else if ($(object, isKindOfClass, _Array())) {
      writeArray(writer, (const Array *) object);
    } else if ($(object, isKindOfClass, _String())) {
      writeString(writer, (const String *) object);
    } else if ($(object, isKindOfClass, _Number())) {
      writeNumber(writer, (const Number *) object);
    } else if ($(object, isKindOfClass, _Boole())) {
      writeBoole(writer, (const Boole *) object);
    } else if ($(object, isKindOfClass, _Null())) {
      writeNull(writer, (const Null *) object);
    }
  }
}

#pragma mark - Reader

/**
 * @brief Internal state for JSON text parsing.
 */
typedef struct {
  const Data *data;
  int options;

  /**
   * @brief The offset of the next byte to read.
   */
  size_t offset;

  /**
   * @brief The first error, with its line and column, or empty.
   */
  char error[256];
} JSONReader;

static ident readValue(JSONReader *reader);

/**
 * @return The next byte, without reading it, or -1 at the end of the input.
 */
static int peekByte(const JSONReader *reader) {

  if (reader->offset < reader->data->length) {
    return reader->data->bytes[reader->offset];
  }

  return -1;
}

/**
 * @return The next byte, or -1 at the end of the input.
 */
static int readByte(JSONReader *reader) {

  const int b = peekByte(reader);
  if (b != -1) {
    reader->offset++;
  }

  return b;
}

/**
 * @brief Records the reader's first error, at the line and column of its offset.
 */
static void readError(JSONReader *reader, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
static void readError(JSONReader *reader, const char *fmt, ...) {

  if (*reader->error) {
    return;
  }

  size_t line = 1, column = 1;
  for (size_t i = 0; i < reader->offset && i < reader->data->length; i++) {
    if (reader->data->bytes[i] == '\n') {
      line++;
      column = 1;
    } else {
      column++;
    }
  }

  char description[192];

  va_list args;
  va_start(args, fmt);
  vsnprintf(description, sizeof(description), fmt, args);
  va_end(args);

  snprintf(reader->error, sizeof(reader->error), "line %zu, column %zu: %s", line, column, description);
}

/**
 * @brief Records that the next byte is not what was expected.
 */
static void readUnexpected(JSONReader *reader, const char *expected) {

  const int b = peekByte(reader);
  if (b == -1) {
    readError(reader, "expected %s, found the end of the input", expected);
  } else if (isprint(b)) {
    readError(reader, "expected %s, found '%c'", expected, b);
  } else {
    readError(reader, "expected %s, found byte 0x%02x", expected, b);
  }
}

/**
 * @brief Skips whitespace and comments, and, between elements, commas.
 * @details Commas are optional, and may trail the last element: nothing is lost by a missing one.
 * Anything else is left for the caller, which reports it unless it is what comes next.
 * @param commas True to skip commas too.
 * @return False if a block comment is not closed.
 */
static bool skipSpace(JSONReader *reader, bool commas) {

  while (true) {
    const int b = peekByte(reader);
    if (b == ' ' || b == '\t' || b == '\n' || b == '\r' || (commas && b == ',')) {
      reader->offset++;
    } else if (b == '/' && reader->offset + 1 < reader->data->length) {
      const int c = reader->data->bytes[reader->offset + 1];
      if (c == '/') {
        while (peekByte(reader) != -1 && peekByte(reader) != '\n') {
          reader->offset++;
        }
      } else if (c == '*') {
        const size_t start = reader->offset;
        reader->offset += 2;
        while (true) {
          const int d = readByte(reader);
          if (d == -1) {
            reader->offset = start;
            readError(reader, "unterminated comment");
            return false;
          }
          if (d == '*' && peekByte(reader) == '/') {
            reader->offset++;
            break;
          }
        }
      } else {
        return true;
      }
    } else {
      return true;
    }
  }
}

/**
 * @brief Reads a JSON-escaped string, whose opening quote has been read.
 */
static String *readString(JSONReader *reader) {

  const size_t start = reader->offset - 1;

  Data *buf = $(alloc(Data), init);

  while (true) {
    int b = readByte(reader);
    if (b == -1) {
      reader->offset = start;
      readError(reader, "unterminated string");
      release(buf);
      return NULL;
    }
    if (b == '"') {
      break;
    }
    if (b == '\\') {
      const size_t escape = reader->offset - 1;
      b = readByte(reader);
      switch (b) {
        case '"':  b = '"';  break;
        case '\\': b = '\\'; break;
        case '/':  b = '/';  break;
        case 'b':  b = '\b'; break;
        case 'f':  b = '\f'; break;
        case 'n':  b = '\n'; break;
        case 'r':  b = '\r'; break;
        case 't':  b = '\t'; break;
        case 'u': {
          unsigned long cp = 0;
          for (int i = 0; i < 4; i++) {
            const int h = readByte(reader);
            if (h == -1 || !isxdigit(h)) {
              reader->offset = escape;
              readError(reader, "invalid \\u escape");
              release(buf);
              return NULL;
            }
            cp = cp * 16 + (unsigned long) (isdigit(h) ? h - '0' : tolower(h) - 'a' + 10);
          }
          if (cp < 0x80) {
            uint8_t byte = (uint8_t) cp;
            $(buf, appendBytes, &byte, 1);
          } else if (cp < 0x800) {
            uint8_t bytes[2] = {
              (uint8_t) (0xC0 | (cp >> 6)),
              (uint8_t) (0x80 | (cp & 0x3F))
            };
            $(buf, appendBytes, bytes, 2);
          } else {
            uint8_t bytes[3] = {
              (uint8_t) (0xE0 | (cp >> 12)),
              (uint8_t) (0x80 | ((cp >> 6) & 0x3F)),
              (uint8_t) (0x80 | (cp & 0x3F))
            };
            $(buf, appendBytes, bytes, 3);
          }
          continue;
        }
        default:
          reader->offset = escape;
          if (b == -1) {
            reader->offset = start;
            readError(reader, "unterminated string");
          } else {
            readError(reader, "invalid escape");
          }
          release(buf);
          return NULL;
      }
    }
    uint8_t byte = (uint8_t) b;
    $(buf, appendBytes, &byte, 1);
  }

  String *string = $$(String, stringWithBytes, buf->bytes, buf->length, STRING_ENCODING_UTF8);
  release(buf);
  return string;
}

/**
 * @brief Reads a JSON number. A leading `+`, or a leading or trailing `.`, is accepted.
 */
static Number *readNumber(JSONReader *reader) {

  const size_t start = reader->offset;

  char chars[64];
  size_t length = 0;

  while (true) {
    const int b = peekByte(reader);
    if (b <= 0 || !strchr("+-.0123456789eE", b)) {
      break;
    }
    if (length == sizeof(chars) - 1) {
      reader->offset = start;
      readError(reader, "number too long");
      return NULL;
    }
    chars[length++] = (char) b;
    reader->offset++;
  }

  chars[length] = '\0';

  char *end;
  const double d = strtod(chars, &end);

  if (length == 0 || end != chars + length) {
    reader->offset = start;
    readError(reader, "invalid number '%s'", chars);
    return NULL;
  }

  return $$(Number, numberWithValue, d);
}

/**
 * @brief Reads one of the literals `true`, `false` or `null`.
 * @return The retained value, or `NULL` if the input does not spell its literal.
 */
static ident readLiteral(JSONReader *reader, const char *literal, ident value) {

  const size_t length = strlen(literal);

  if (reader->data->length - reader->offset >= length &&
      memcmp(reader->data->bytes + reader->offset, literal, length) == 0) {
    reader->offset += length;
    return retain(value);
  }

  readError(reader, "expected '%s'", literal);
  return NULL;
}

/**
 * @brief Reads a JSON object (Dictionary), whose opening brace has been read.
 */
static Dictionary *readObject(JSONReader *reader) {

  const size_t start = reader->offset - 1;

  Dictionary *object = $(alloc(Dictionary), init);

  while (skipSpace(reader, true)) {

    const int b = peekByte(reader);
    if (b == '}') {
      reader->offset++;
      return object;
    }

    if (b == -1) {
      reader->offset = start;
      readError(reader, "unterminated object");
      break;
    }

    if (b != '"') {
      readUnexpected(reader, "a key or '}'");
      break;
    }

    reader->offset++;

    String *key = readString(reader);
    if (key == NULL) {
      break;
    }

    if (!skipSpace(reader, false)) {
      release(key);
      break;
    }

    if (peekByte(reader) != ':') {
      readUnexpected(reader, "':' after a key");
      release(key);
      break;
    }

    reader->offset++;

    ident obj = readValue(reader);
    if (obj == NULL) {
      release(key);
      break;
    }

    $(object, setObjectForKey, obj, key);

    release(key);
    release(obj);
  }

  release(object);
  return NULL;
}

/**
 * @brief Reads a JSON array, whose opening bracket has been read.
 */
static Array *readArray(JSONReader *reader) {

  const size_t start = reader->offset - 1;

  Array *array = $(alloc(Array), init);

  while (skipSpace(reader, true)) {

    const int b = peekByte(reader);
    if (b == ']') {
      reader->offset++;
      return array;
    }

    if (b == -1) {
      reader->offset = start;
      readError(reader, "unterminated array");
      break;
    }

    Object *obj = readValue(reader);
    if (obj == NULL) {
      break;
    }

    $(array, addObject, obj);
    release(obj);
  }

  release(array);
  return NULL;
}

/**
 * @brief Reads any JSON value, after any whitespace and comments.
 */
static ident readValue(JSONReader *reader) {

  if (!skipSpace(reader, false)) {
    return NULL;
  }

  const int b = peekByte(reader);
  switch (b) {
    case '{':
      reader->offset++;
      return readObject(reader);
    case '[':
      reader->offset++;
      return readArray(reader);
    case '"':
      reader->offset++;
      return readString(reader);
    case 't':
      return readLiteral(reader, "true", $$(Boole, True));
    case 'f':
      return readLiteral(reader, "false", $$(Boole, False));
    case 'n':
      return readLiteral(reader, "null", $$(Null, null));
    default:
      if (b == '+' || b == '-' || b == '.' || isdigit(b)) {
        return readNumber(reader);
      }
      readUnexpected(reader, "a value");
      return NULL;
  }
}

#pragma mark - JSONContext

/**
 * @fn Data *JSONContext::dataFromObject(JSONContext *self, const ident obj, int options)
 * @memberof JSONContext
 */
static Data *dataFromObject(JSONContext *self, const ident obj, int options) {

  (void) self;

  if (obj) {
    JSONWriter writer = {
      .data = $(alloc(Data), init),
      .options = options
    };

    writeElement(&writer, obj);

    return (Data *) writer.data;
  }

  return NULL;
}

/**
 * @fn Data *JSONContext::dataFromStruct(JSONContext *self, const JSONProperties *properties, const ident instance)
 * @memberof JSONContext
 */
static Data *dataFromStruct(JSONContext *self, const JSONProperties *properties, const ident instance) {

  Dictionary *dict = $(self, dictionaryFromStruct, properties, instance);
  Data *data = dataFromObject(self, dict, 0);
  release(dict);
  return data;
}

/**
 * @fn Data *JSONContext::dataFromStructs(JSONContext *self, const JSONProperties *properties, const ident instances, size_t count)
 * @memberof JSONContext
 */
static Data *dataFromStructs(JSONContext *self, const JSONProperties *properties, const ident instances, size_t count) {

  if (!count) {
    return NULL;
  }

  Array *array = $(alloc(Array), init);

  for (size_t i = 0; i < count; i++) {
    const ident instance = instances + i * properties->size;
    Dictionary *dict = $(self, dictionaryFromStruct, properties, instance);
    $(array, addObject, dict);
    release(dict);
  }

  Data *data = dataFromObject(self, array, 0);
  release(array);
  return data;
}

/**
 * @brief Serializes a C struct instance to a Dictionary.
 */
static Dictionary *dictionaryFromStruct(JSONContext *self, const JSONProperties *properties, const ident instance) {

  if (!properties || !instance) {
    return NULL;
  }

  Dictionary *dict = $(alloc(Dictionary), init);

  for (const JSONProperty *p = properties->properties; p->key; p++) {
    if (!p->serializer) {
      continue;
    }

    const ident field = instance + p->offset;
    ident val = p->serializer(properties, p, field, p->data, self);

    if (val) {
      String *key = $$(String, stringWithCharacters, p->key);
      $(dict, setObjectForKey, val, key);
      release(key);
      release(val);
    }
  }

  return (Dictionary *) dict;
}

/**
 * @see Object::init(Object *)
 */
static JSONContext *init(JSONContext *self) {
  return (JSONContext *) super(Object, self, init);
}

/**
 * @fn ident JSONContext::objectFromData(JSONContext *self, const Data *data, int options)
 * @memberof JSONContext
 */
static ident objectFromData(JSONContext *self, const Data *data, int options) {

  if (data && data->length) {
    JSONReader reader = {
      .data = data,
      .options = options
    };

    if (data->length >= 3 && memcmp(data->bytes, "\xEF\xBB\xBF", 3) == 0) {
      reader.offset = 3; // a UTF-8 byte order mark
    }

    ident obj = readValue(&reader);
    if (obj) {
      if (skipSpace(&reader, false) && peekByte(&reader) != -1) {
        readUnexpected(&reader, "the end of the input");
      }
      if (*reader.error) {
        obj = release(obj);
      }
    }

    if (obj == NULL) {
      addError(self, 1, NULL, *reader.error ? reader.error : "JSON parse error");
    }

    return obj;
  }

  return NULL;
}

/**
 * @brief Deserializes a Dictionary into a C struct.
 */
static bool structFromDictionary(JSONContext *self, const JSONProperties *properties, const Dictionary *dictionary, ident instance) {

  if (!properties || !dictionary || !instance) {
    return false;
  }

  bool ok = true;

  for (const JSONProperty *p = properties->properties; p->key; p++) {
    if (!p->deserializer) {
      continue;
    }

    String *key = $$(String, stringWithCharacters, p->key);
    const Object *val = $(dictionary, objectForKey, key);
    release(key);

    if (!val) {
      continue;
    }

    if (!p->deserializer(properties, p, val, instance + p->offset, self)) {
      addError(self, 2, p->key, "type mismatch");
      ok = false;
    }
  }

  return ok;
}

/**
 * @brief Deserializes a JSON Array into an array of C structs.
 */
static size_t structsFromArray(JSONContext *self, const JSONProperties *properties, const Array *array, ident instances, size_t count) {

  if (!properties || !array || !instances || !count) {
    return 0;
  }

  const size_t n = min(array->count, count);

  for (size_t i = 0; i < n; i++) {
    const Dictionary *dictionary = cast(Dictionary, $(array, objectAtIndex, i));
    $(self, structFromDictionary, properties, dictionary, instances + i * properties->size);
  }

  return n;
}

/**
 * @fn bool JSONContext::structFromData(JSONContext *self, const JSONProperties *properties, const Data *data, ident instance)
 * @memberof JSONContext
 */
static bool structFromData(JSONContext *self, const JSONProperties *properties, const Data *data, ident instance) {

  ident obj = $(self, objectFromData, data, 0);
  if (!obj || !$((Object *) obj, isKindOfClass, _Dictionary())) {
    release(obj);
    return false;
  }

  const bool ok = structFromDictionary(self, properties, (Dictionary *) obj, instance);

  release(obj);
  return ok;
}

/**
 * @fn size_t JSONContext::structsFromData(JSONContext *self, const JSONProperties *properties, const Data *data, ident instances, size_t count)
 * @memberof JSONContext
 */
static size_t structsFromData(JSONContext *self, const JSONProperties *properties, const Data *data, ident instances, size_t count) {

  ident obj = objectFromData(self, data, 0);
  if (!obj || !$((Object *) obj, isKindOfClass, _Array())) {
    release(obj);
    return 0;
  }

  const size_t n = structsFromArray(self, properties, (Array *) obj, instances, count);

  release(obj);
  return n;
}

#pragma mark - Class lifecycle

/**
 * @see Class::destroy(Class *)
 */
static void destroy(Class *clazz) {
  (void) clazz;
}

/**
 * @see Class::initialize(Class *)
 */
static void initialize(Class *clazz) {

  ((ObjectInterface *) clazz->interface)->dealloc = dealloc;

  ((JSONContextInterface *) clazz->interface)->dataFromObject = dataFromObject;
  ((JSONContextInterface *) clazz->interface)->dataFromStruct = dataFromStruct;
  ((JSONContextInterface *) clazz->interface)->dataFromStructs = dataFromStructs;
  ((JSONContextInterface *) clazz->interface)->dictionaryFromStruct = dictionaryFromStruct;
  ((JSONContextInterface *) clazz->interface)->init = init;
  ((JSONContextInterface *) clazz->interface)->objectFromData = objectFromData;
  ((JSONContextInterface *) clazz->interface)->structFromData = structFromData;
  ((JSONContextInterface *) clazz->interface)->structsFromData = structsFromData;
  ((JSONContextInterface *) clazz->interface)->structFromDictionary = structFromDictionary;
  ((JSONContextInterface *) clazz->interface)->structsFromArray = structsFromArray;
}

/**
 * @fn Class *JSONContext::_JSONContext(void)
 * @memberof JSONContext
 */
Class *_JSONContext(void) {
  static Class *clazz;
  static Once once;

  do_once(&once, {
    clazz = _initialize(&(const ClassDef) {
      .name = "JSONContext",
      .superclass = _Object(),
      .instanceSize = sizeof(JSONContext),
      .interfaceSize = sizeof(JSONContextInterface),
      .initialize = initialize,
      .destroy = destroy,
    });
  });

  return clazz;
}

#undef _Class
