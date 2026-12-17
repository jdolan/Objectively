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

#include <check.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#include "Objectively.h"

static char *path;

START_TEST(json) {

  JSONContext *ctx = $(alloc(JSONContext), init);

  Data *data0 = $(alloc(Data), initWithContentsOfFile, path);
  ck_assert_ptr_ne(NULL, data0);

  Dictionary *dict0 = $(ctx, objectFromData, data0, 0);
  ck_assert(dict0->count);

  Data *data1 = $(ctx, dataFromObject, dict0, JSON_WRITE_PRETTY | JSON_WRITE_SORTED);
  ck_assert_ptr_ne(NULL, data1);
  ck_assert($((Object *) data0, isEqual, (Object *) data1));

  Dictionary *dict1 = $(ctx, objectFromData, data1, 0);
  ck_assert_int_eq(dict0->count, dict1->count);
  ck_assert($((Object *) dict0, isEqual, (Object *) dict1));

  Object *notFound = $$(JSONPath, objectForKeyPath, dict0, "$.notFound");
  ck_assert_ptr_eq(NULL, notFound);

  Object *root = $$(JSONPath, objectForKeyPath, dict0, "$");
  ck_assert_ptr_eq(dict0, root);

  Number *dataStoreInitConns = $$(JSONPath, objectForKeyPath, dict0, "$.web-app.servlet[0].init-param.dataStoreInitConns");
  ck_assert(dataStoreInitConns != NULL);
  ck_assert_int_eq(10, (int) dataStoreInitConns->value);

  release(data0);
  release(data1);
  release(dict0);
  release(dict1);
  release(ctx);

} END_TEST

/**
 * @brief Verifies that writeString escapes special characters and that
 * readString correctly round-trips them back.
 */
START_TEST(json_escaping) {

  static const struct escape_case {
    const char *key;
    const char *value;
  } cases[] = {
    { "quote", "say \"hello\"" },         // embedded double-quote
    { "backslash", "C:\\Users\\player" }, // backslashes
    { "newline", "line1\nline2" },        // \n
    { "tab", "col1\tcol2" },              // \t
    { "cr", "carriage\rreturn" },         // \r
    { "backspace", "back\bspace" },       // \b
    { "formfeed", "form\ffeed" },         // \f
    { "control", "esc\033char" },         // raw control char (ESC, \u001b)
    { "utf8", "\xc3\xa9l\xc3\xa8ve" },    // UTF-8 passthrough (eeleve)
    { "combined", "\"\\n\t\r\b\f\001" },  // several specials in one value
  };

  JSONContext *ctx = $(alloc(JSONContext), init);

  Dictionary *dict0 = $(alloc(Dictionary), init);
  for (size_t i = 0; i < lengthof(cases); i++) {
    String *key = $$(String, stringWithCharacters, cases[i].key);
    String *val = $$(String, stringWithCharacters, cases[i].value);
    $(dict0, setObjectForKey, val, key);
    release(key);
    release(val);
  }

  Data *data = $(ctx, dataFromObject, dict0, 0);
  ck_assert_ptr_ne(NULL, data);

  for (size_t i = 0; i < data->length; i++) {
    unsigned char b = ((unsigned char *) data->bytes)[i];
    ck_assert_msg(b >= 0x20 || b == '\0', "raw control char 0x%02x at offset %zu", b, i);
  }

  Dictionary *dict1 = $(ctx, objectFromData, data, 0);
  ck_assert_ptr_ne(NULL, dict1);

  for (size_t i = 0; i < lengthof(cases); i++) {
    String *key = $$(String, stringWithCharacters, cases[i].key);
    String *val = $(dict1, objectForKey, key);
    ck_assert_ptr_ne(NULL, val);
    ck_assert_str_eq(cases[i].value, val->chars);
    release(key);
  }

  release(data);
  release(dict0);
  release(dict1);
  release(ctx);

} END_TEST

/**
 * @brief Verifies that dataFromObject handles an Array at the top level.
 */
START_TEST(json_array_toplevel) {

  JSONContext *ctx = $(alloc(JSONContext), init);

  Array *arr = $(alloc(Array), init);

  String *s1 = $$(String, stringWithCharacters, "hello");
  String *s2 = $$(String, stringWithCharacters, "world");
  $(arr, addObject, s1);
  $(arr, addObject, s2);
  release(s1);
  release(s2);

  Data *data = $(ctx, dataFromObject, arr, 0);
  ck_assert_ptr_ne(NULL, data);

  ck_assert_int_eq('[', ((const char *) data->bytes)[0]);
  ck_assert_int_eq(']', ((const char *) data->bytes)[data->length - 1]);

  Array *parsed = $(ctx, objectFromData, data, 0);
  ck_assert_ptr_ne(NULL, parsed);
  ck_assert_int_eq(2, (int) parsed->count);

  String *r0 = $(parsed, objectAtIndex, 0);
  String *r1 = $(parsed, objectAtIndex, 1);
  ck_assert_str_eq("hello", r0->chars);
  ck_assert_str_eq("world", r1->chars);

  release(data);
  release(arr);
  release(parsed);
  release(ctx);

} END_TEST

/**
 * @brief Tests dataFromStruct, dataFromStructs, structFromData, and
 * structsFromData with a representative C struct.
 */
START_TEST(json_struct_properties) {

  typedef struct {
    char name[64];
    char *tag;
    int score;
    double ratio;
    bool active;
  } TestStruct;

  const JSONProperties properties = MakeJSONProperties(TestStruct,
    MakeJSONProperty(TestStruct, name, JSONSerializeCharacters, JSONDeserializeCharacters, NULL),
    MakeJSONProperty(TestStruct, tag, JSONSerializeCString, JSONDeserializeCString, NULL),
    MakeJSONProperty(TestStruct, score, JSONSerializeInt32, JSONDeserializeInt32, NULL),
    MakeJSONProperty(TestStruct, ratio, JSONSerializeDouble, JSONDeserializeDouble, NULL),
    MakeJSONProperty(TestStruct, active, JSONSerializeBoole, JSONDeserializeBoole, NULL)
  );

  TestStruct instances[2] = {
    { .name = "Alice", .tag = "hero", .score = 42, .ratio = 0.75, .active = true  },
    { .name = "Bob", .tag = "villain", .score = -7, .ratio = 0.25, .active = false },
  };

  JSONContext *ctx = $(alloc(JSONContext), init);

  String *kName = $$(String, stringWithCharacters, "name");
  String *kTag = $$(String, stringWithCharacters, "tag");
  String *kScore = $$(String, stringWithCharacters, "score");
  String *kRatio = $$(String, stringWithCharacters, "ratio");
  String *kActive = $$(String, stringWithCharacters, "active");

  Data *singleData = $(ctx, dataFromStruct, &properties, &instances[0]);
  ck_assert_ptr_ne(NULL, singleData);

  Dictionary *singleDict = $(ctx, objectFromData, singleData, 0);
  ck_assert_ptr_ne(NULL, singleDict);
  ck_assert_str_eq("Alice", ((String *) $(singleDict, objectForKey, kName))->chars);
  ck_assert_str_eq("hero",  ((String *) $(singleDict, objectForKey, kTag))->chars);
  ck_assert_int_eq(42, (int) ((Number *) $(singleDict, objectForKey, kScore))->value);
  ck_assert(((Boole *) $(singleDict, objectForKey, kActive))->value);
  release(singleDict);

  TestStruct singleOut = { 0 };
  ck_assert($(ctx, structFromData, &properties, singleData, &singleOut));
  ck_assert_str_eq("Alice", singleOut.name);
  ck_assert_str_eq("hero",  singleOut.tag);
  ck_assert_int_eq(42, (int) singleOut.score);
  ck_assert(singleOut.ratio > 0.74 && singleOut.ratio < 0.76);
  ck_assert(singleOut.active == true);
  free(singleOut.tag);

  release(singleData);
  release(kName); release(kTag); release(kScore); release(kRatio); release(kActive);

  Data *data = $(ctx, dataFromStructs, &properties, instances, 2);
  ck_assert_ptr_ne(NULL, data);
  ck_assert_int_eq('[', ((const char *) data->bytes)[0]);

  Array *parsed = $(ctx, objectFromData, data, 0);
  ck_assert_ptr_ne(NULL, parsed);
  ck_assert_int_eq(2, (int) parsed->count);

  Dictionary *d0 = $(parsed, objectAtIndex, 0);
  Dictionary *d1 = $(parsed, objectAtIndex, 1);

  String *k = $$(String, stringWithCharacters, "name");
  ck_assert_str_eq("Alice", ((String *) $(d0, objectForKey, k))->chars);
  ck_assert_str_eq("Bob", ((String *) $(d1, objectForKey, k))->chars);
  release(k);

  k = $$(String, stringWithCharacters, "active");
  ck_assert(((Boole *) $(d0, objectForKey, k))->value == true);
  ck_assert(((Boole *) $(d1, objectForKey, k))->value == false);
  release(k);

  release(parsed);

  TestStruct out[2] = { 0 };
  size_t n = $(ctx, structsFromData, &properties, data, out, 2);
  ck_assert_int_eq(2, (int) n);

  ck_assert_str_eq("Alice", out[0].name);
  ck_assert_str_eq("hero", out[0].tag);
  ck_assert_int_eq(42, out[0].score);
  ck_assert(out[0].ratio > 0.74 && out[0].ratio < 0.76);
  ck_assert(out[0].active == true);

  ck_assert_str_eq("Bob", out[1].name);
  ck_assert_str_eq("villain", out[1].tag);
  ck_assert_int_eq(-7, out[1].score);
  ck_assert(out[1].ratio > 0.24 && out[1].ratio < 0.26);
  ck_assert(out[1].active == false);

  free(out[0].tag);
  free(out[1].tag);
  release(data);
  release(ctx);

} END_TEST

typedef struct {
  char name[64];
  int score;
} JsonNestedEntry;

typedef struct {
  char title[64];
  JsonNestedEntry owner;
  JsonNestedEntry items[2];
  size_t num_items;
} JsonNestedResponse;

static const JSONProperties json_nested_entry_properties = MakeJSONProperties(JsonNestedEntry,
  MakeJSONProperty(JsonNestedEntry, name,  NULL, JSONDeserializeCharacters, NULL),
  MakeJSONProperty(JsonNestedEntry, score, NULL, JSONDeserializeInt32, NULL)
);

static const JSONArrayProperties json_nested_response_items = {
  .properties   = &json_nested_entry_properties,
  .capacity = lengthof(((JsonNestedResponse *) 0)->items),
  .count = offsetof(JsonNestedResponse, num_items),
};

static const JSONProperties json_nested_response_properties = MakeJSONProperties(JsonNestedResponse,
  MakeJSONProperty(JsonNestedResponse, title, NULL, JSONDeserializeCharacters, NULL),
  MakeJSONProperty(JsonNestedResponse, owner, NULL, JSONDeserializeStruct, (ident) &json_nested_entry_properties),
  MakeJSONProperty(JsonNestedResponse, items, NULL, JSONDeserializeArray, (ident) &json_nested_response_items)
);

/**
 * @brief Tests nested JSONSerializer/JSONDeserializer helpers with object and array parsing.
 */
START_TEST(json_nested_callbacks) {

  JSONContext *ctx = $(alloc(JSONContext), init);

  Dictionary *dict = $(alloc(Dictionary), init);

  String *kTitle = $$(String, stringWithCharacters, "title");
  String *vTitle = $$(String, stringWithCharacters, "outer");
  $(dict, setObjectForKey, vTitle, kTitle);
  release(kTitle);
  release(vTitle);

  Dictionary *owner = $(alloc(Dictionary), init);
  String *kName = $$(String, stringWithCharacters, "name");
  String *vName = $$(String, stringWithCharacters, "Alice");
  $(owner, setObjectForKey, vName, kName);
  release(kName);
  release(vName);

  String *kScore = $$(String, stringWithCharacters, "score");
  Number *vScore = $$(Number, numberWithValue, 7);
  $(owner, setObjectForKey, vScore, kScore);
  release(kScore);
  release(vScore);

  String *kOwner = $$(String, stringWithCharacters, "owner");
  $(dict, setObjectForKey, owner, kOwner);
  release(kOwner);
  release(owner);

  Array *items = $(alloc(Array), init);
  for (size_t i = 0; i < 2; i++) {
    Dictionary *item = $(alloc(Dictionary), init);

    String *key = $$(String, stringWithCharacters, "name");
    String *name = $$(String, stringWithCharacters, i == 0 ? "one" : "two");
    $(item, setObjectForKey, name, key);
    release(key);
    release(name);

    key = $$(String, stringWithCharacters, "score");
    Number *score = $$(Number, numberWithValue, (double) (i + 1));
    $(item, setObjectForKey, score, key);
    release(key);
    release(score);

    $(items, addObject, item);
    release(item);
  }

  String *kItems = $$(String, stringWithCharacters, "items");
  $(dict, setObjectForKey, items, kItems);
  release(kItems);
  release(items);

  Data *data = $(ctx, dataFromObject, dict, 0);
  ck_assert_ptr_ne(NULL, data);

  JsonNestedResponse response = { 0 };
  ck_assert($(ctx, structFromData, &json_nested_response_properties, data, &response));

  ck_assert_str_eq("outer", response.title);
  ck_assert_str_eq("Alice", response.owner.name);
  ck_assert_int_eq(7, (int) response.owner.score);
  ck_assert_int_eq(2, (int) response.num_items);
  ck_assert_str_eq("one", response.items[0].name);
  ck_assert_int_eq(1, (int) response.items[0].score);
  ck_assert_str_eq("two", response.items[1].name);
  ck_assert_int_eq(2, (int) response.items[1].score);

  release(data);
  release(dict);
  release(ctx);

} END_TEST

/**
 * @brief Tests dataFromStructs with a struct mirroring `g_Frag` from Quetoo,
 * exercising the exact property types and edge cases seen in production.
 */
START_TEST(json_Frag) {

#define FRAG_QPATH 64

  typedef struct {
    char level[FRAG_QPATH];
    char attacker[FRAG_QPATH];
    char attackerGuid[FRAG_QPATH];
    bool attackerAi;
    char target[FRAG_QPATH];
    char targetGuid[FRAG_QPATH];
    bool targetAi;
    char weapon[FRAG_QPATH];
    int mod;
    int damage;
    int time;
  } Frag;

  const JSONProperties properties = MakeJSONProperties(Frag,
    MakeJSONProperty(Frag, level, JSONSerializeCharacters, NULL, NULL),
    MakeJSONProperty(Frag, attacker, JSONSerializeCharacters, NULL, NULL),
    MakeJSONProperty(Frag, attackerGuid, JSONSerializeCharacters, NULL, NULL),
    MakeJSONProperty(Frag, attackerAi, JSONSerializeBoole, NULL, NULL),
    MakeJSONProperty(Frag, target, JSONSerializeCharacters, NULL, NULL),
    MakeJSONProperty(Frag, targetGuid, JSONSerializeCharacters, NULL, NULL),
    MakeJSONProperty(Frag, targetAi, JSONSerializeBoole, NULL, NULL),
    MakeJSONProperty(Frag, weapon, JSONSerializeCharacters, NULL, NULL),
    MakeJSONProperty(Frag, mod, JSONSerializeInt32, NULL, NULL),
    MakeJSONProperty(Frag, damage, JSONSerializeInt32, NULL, NULL),
    MakeJSONProperty(Frag, time, JSONSerializeUint32, NULL, NULL)
  );

  Frag frags[] = {
    {
      .level = "edge",
      .attacker = "jdolan", .attackerGuid = "3a56346d46f8e00b88232df6db2b4595", .attackerAi = false,
      .target = "Skies912", .targetGuid  = "02bd0844f98709ceb87a9c41998484228", .targetAi = false,
      .weapon = "rockets", .mod = 1, .damage = 80, .time = 12345
    },
    {
      .level = "edge",
      .attacker = "jdolan", .attackerGuid = "3a56346d46f8e00b88232df6db2b4595", .attackerAi = false,
      .target = "[BOT] Makron", .targetGuid = "81f97126cfaa1b4c41f152d76fee16b3", .targetAi = true,
      .weapon = "railgun", .mod = 7, .damage = 100, .time = 23456
    },
    {
      .level = "edge",
      .attacker = "[BOT] Brain", .attackerGuid = "b19e1c04f191f77ea2cd73552997a603", .attackerAi = true,
      .target = "Skies912", .targetGuid = "02bd0844f98709ceb87a9c41998484228", .targetAi = false,
      .weapon = "plasma", .mod = 3, .damage = 60, .time = 34567
    },
    {
      .level = "edge",
      .attacker = "jdolan", .attackerGuid = "3a56346d46f8e00b88232df6db2b4595", .attackerAi = false,
      .target = "jdolan", .targetGuid   = "3a56346d46f8e00b88232df6db2b4595", .targetAi = false,
      .weapon = "", .mod = 0, .damage = 0, .time = 45678
    },
    {
      .level = "edge",
      .attacker = "Skies912", .attackerGuid = "02bd0844f98709ceb87a9c41998484228", .attackerAi = false,
      .target = "jdolan",   .targetGuid   = "3a56346d46f8e00b88232df6db2b4595", .targetAi = false,
      .weapon = "bfg", .mod = 9, .damage = 0, .time = 56789
    },
    {
      .level = "edge",
      .attacker = "jdolan", .attackerGuid = "3a56346d46f8e00b88232df6db2b4595", .attackerAi = false,
      .target = "[BOT] Gladiator", .targetGuid = "73c6bc5c39e6b7fbbca031eeadf71c09", .targetAi = true,
      .weapon = "hyperblaster", .mod = 5, .damage = 50, .time = 1781060274
    },
  };
  const size_t n = sizeof(frags) / sizeof(frags[0]);

  JSONContext *ctx = $(alloc(JSONContext), init);

  Data *data = $(ctx, dataFromStructs, &properties, frags, n);
  ck_assert_ptr_ne(NULL, data);
  ck_assert_int_eq('[', ((const char *) data->bytes)[0]);

  Array *parsed = $(ctx, objectFromData, data, 0);
  ck_assert_ptr_ne(NULL, parsed);
  ck_assert_int_eq((int) n, (int) parsed->count);

  {
    Dictionary *d = $(parsed, objectAtIndex, 0);
    String *k;

    k = $$(String, stringWithCharacters, "attacker");
    ck_assert_str_eq("jdolan", ((String *) $(d, objectForKey, k))->chars);
    release(k);

    k = $$(String, stringWithCharacters, "attackerAi");
    ck_assert(((Boole *) $(d, objectForKey, k))->value == false);
    release(k);

    k = $$(String, stringWithCharacters, "targetAi");
    ck_assert(((Boole *) $(d, objectForKey, k))->value == false);
    release(k);

    k = $$(String, stringWithCharacters, "mod");
    ck_assert_int_eq(1, (int) ((Number *) $(d, objectForKey, k))->value);
    release(k);
  }

  {
    Dictionary *d = $(parsed, objectAtIndex, 3);
    String *k = $$(String, stringWithCharacters, "weapon");
    ck_assert_ptr_eq(NULL, $(d, objectForKey, k));
    release(k);
  }

  {
    Dictionary *d = $(parsed, objectAtIndex, 5);
    String *k = $$(String, stringWithCharacters, "time");
    Number *t = $(d, objectForKey, k);
    ck_assert_ptr_ne(NULL, t);
    ck_assert_int_eq(1781060274, (int) t->value);
    release(k);
  }

  release(parsed);
  release(data);
  release(ctx);

#undef FRAG_QPATH

} END_TEST

/**
 * @brief Tests Object-type serializers/deserializers: String, URL, Date,
 * Array, Set, Dictionary.
 */
START_TEST(json_object_properties) {

  typedef struct {
    String *name;
    URL *url;
    Date *date;
    Array *tags;
    Set *flags;
    Dictionary *meta;
  } TestRecord;

  const JSONProperties properties = MakeJSONProperties(TestRecord,
    MakeJSONProperty(TestRecord, name, JSONSerializeString, JSONDeserializeString, NULL),
    MakeJSONProperty(TestRecord, url, JSONSerializeURL, JSONDeserializeURL, NULL),
    MakeJSONProperty(TestRecord, date, JSONSerializeDate, JSONDeserializeDate, NULL),
    MakeJSONProperty(TestRecord, tags, JSONSerializeObjectArray, JSONDeserializeObjectArray, NULL),
    MakeJSONProperty(TestRecord, flags, JSONSerializeSet, JSONDeserializeSet, NULL),
    MakeJSONProperty(TestRecord, meta, JSONSerializeDictionary, JSONDeserializeDictionary, NULL)
  );

  JSONContext *ctx = $(alloc(JSONContext), init);

  // Build a source record with Objectively objects.
  TestRecord src = { 0 };
  src.name = $(alloc(String), initWithCharacters, "quetoo");
  src.url  = $(alloc(URL), initWithCharacters, "https://quetoo.org");
  src.date = $$(Date, dateWithTimeSinceNow, NULL);

  src.tags = $(alloc(Array), init);
  String *t1 = $$(String, stringWithCharacters, "fps");
  String *t2 = $$(String, stringWithCharacters, "oss");
  $(src.tags, addObject, t1);
  $(src.tags, addObject, t2);
  release(t1); release(t2);

  src.flags = $(alloc(Set), init);
  String *f1 = $$(String, stringWithCharacters, "dedicated");
  $(src.flags, addObject, f1);
  release(f1);

  src.meta = $(alloc(Dictionary), init);
  String *mk = $$(String, stringWithCharacters, "version");
  Number *mv = $$(Number, numberWithValue, 1.0);
  $(src.meta, setObjectForKey, mv, mk);
  release(mk); release(mv);

  // Serialize → JSON.
  Data *data = $(ctx, dataFromStruct, &properties, &src);
  ck_assert_ptr_ne(NULL, data);

  // Deserialize back into a fresh record.
  TestRecord dst = { 0 };
  ck_assert($(ctx, structFromData, &properties, data, &dst));

  ck_assert_ptr_ne(NULL, dst.name);
  ck_assert_str_eq("quetoo", dst.name->chars);

  ck_assert_ptr_ne(NULL, dst.url);
  ck_assert_str_eq("https://quetoo.org", dst.url->urlString->chars);

  ck_assert_ptr_ne(NULL, dst.date);

  ck_assert_ptr_ne(NULL, dst.tags);
  ck_assert_int_eq(2, (int) ((Array *) dst.tags)->count);

  ck_assert_ptr_ne(NULL, dst.flags);
  ck_assert_int_eq(1, (int) ((Set *) dst.flags)->count);

  ck_assert_ptr_ne(NULL, dst.meta);
  String *vk = $$(String, stringWithCharacters, "version");
  Number *vv = $((Dictionary *) dst.meta, objectForKey, vk);
  ck_assert_ptr_ne(NULL, vv);
  ck_assert(vv->value == 1.0);
  release(vk);

  release(src.name);
  release(src.url);
  release(src.date);
  release(src.tags);
  release(src.flags);
  release(src.meta);

  release(dst.name);
  release(dst.url);
  release(dst.date);
  release(dst.tags);
  release(dst.flags);
  release(dst.meta);

  release(data);
  release(ctx);

} END_TEST

/**
 * @brief Parses `text`, which the parsed Data does not own.
 */
static ident parse(JSONContext *ctx, const char *text) {

  Data *data = $$(Data, dataWithConstMemory, (ident) text, strlen(text));
  ident obj = $(ctx, objectFromData, data, 0);
  release(data);

  return obj;
}

/**
 * @return `text`, parsed and written again with sorted keys, or `NULL` if it does not parse.
 */
static char *reparse(const char *text) {

  JSONContext *ctx = $(alloc(JSONContext), init);

  char *chars = NULL;

  ident obj = parse(ctx, text);
  if (obj) {
    Data *data = $(ctx, dataFromObject, obj, JSON_WRITE_SORTED);
    chars = strndup((const char *) data->bytes, data->length);
    release(data);
    release(obj);
  }

  release(ctx);
  return chars;
}

/**
 * @brief Verifies what the parser accepts beyond standard JSON: comments wherever whitespace may
 * stand, missing and trailing commas, a byte order mark, and a leading `+` or `.` in a number.
 */
START_TEST(json_lax) {

  static const struct {
    const char *text, *expected;
  } cases[] = {
    { "{\"a\": 1, // one\n \"b\": 2}", "{\"a\": 1, \"b\": 2}" },
    { "[1, 2 // was 3\n]", "[1, 2]" },
    { "{\"a\": // about 2\n 1}", "{\"a\": 1}" },
    { "{\"a\": /* the \"real\" one, ends } */ 1}", "{\"a\": 1}" },
    { "{\"a\": 1, // the \"real\" one, ends }\n \"b\": 2}", "{\"a\": 1, \"b\": 2}" },
    { "// before\n{\"a\": 1} // after", "{\"a\": 1}" },
    { "{\"a\": 1 \"b\": [1 2]}", "{\"a\": 1, \"b\": [1, 2]}" },
    { "{\"a\": [1, 2,], \"b\": 3,}", "{\"a\": [1, 2], \"b\": 3}" },
    { "\xEF\xBB\xBF{\"a\": 1}", "{\"a\": 1}" },
    { "[+1, .5, 2., -3e2]", "[1, 0.5, 2, -300]" },
  };

  for (size_t i = 0; i < lengthof(cases); i++) {
    char *actual = reparse(cases[i].text);
    char *expected = reparse(cases[i].expected);
    ck_assert_msg(actual != NULL, "failed to parse %s", cases[i].text);
    ck_assert_str_eq(expected, actual);
    free(actual);
    free(expected);
  }

} END_TEST

/**
 * @brief Verifies that empty strings, as keys and as values, are read and written with sorted keys.
 */
START_TEST(json_empty_strings) {

  char *actual = reparse("{\"b\": \"\", \"\": [\"\", \"a\"], \"a\": {\"\": 1}}");
  ck_assert_ptr_ne(NULL, actual);
  ck_assert_str_eq("{\"\": [\"\",\"a\"],\"a\": {\"\": 1},\"b\": \"\"}", actual);
  free(actual);

} END_TEST

/**
 * @brief Verifies that anything else is an error, at the line and column at which it was found.
 */
START_TEST(json_strict) {

  static const struct {
    const char *text, *error;
  } cases[] = {
    { "{mass: 705}", "line 1, column 2: expected a key or '}', found 'm'" },
    { "{\"mass\": 7O5}", "line 1, column 11: expected a key or '}', found 'O'" },
    { "{\"faction\": entente}", "line 1, column 13: expected a value, found 'e'" },
    { "{\"a\" 1}", "line 1, column 6: expected ':' after a key, found '1'" },
    { "{\n  \"a\": 1,\n  \"b\": [1, 2", "line 3, column 8: unterminated array" },
    { "{\"a\": 1", "line 1, column 1: unterminated object" },
    { "{\"a\": \"abc", "line 1, column 7: unterminated string" },
    { "{\"a\": 1}}", "line 1, column 9: expected the end of the input, found '}'" },
    { "[1, /* note", "line 1, column 5: unterminated comment" },
    { "{\"a\": nan}", "line 1, column 7: expected 'null'" },
    { "[1.2.3]", "line 1, column 2: invalid number '1.2.3'" },
    { "[\"\\x\"]", "line 1, column 3: invalid escape" },
    { "[\"\\u12G4\"]", "line 1, column 3: invalid \\u escape" },
    { "  ", "line 1, column 3: expected a value, found the end of the input" },
  };

  for (size_t i = 0; i < lengthof(cases); i++) {
    JSONContext *ctx = $(alloc(JSONContext), init);

    ident obj = parse(ctx, cases[i].text);
    ck_assert_msg(obj == NULL, "parsed %s", cases[i].text);

    ck_assert_ptr_ne(NULL, ctx->errors);
    ck_assert_int_eq(1, (int) ctx->errors->count);

    const Error *error = $(ctx->errors, firstObject);
    ck_assert_str_eq(cases[i].error, error->message->chars);

    release(ctx);
  }

} END_TEST

/**
 * @brief Verifies that the parser reads no further than the end of its input, however the input
 * ends, by placing it at the end of a page that is followed by one that may not be read.
 */
START_TEST(json_bounds) {

  static const struct {
    const char *text;
    bool parses;
  } cases[] = {
    { "{\"a\": 1, \"b\": [1, 2", false },
    { "{\"a\" 1", false },
    { "{\"a\": \"abc", false },
    { "[\"\\u12", false },
    { "[1, /* note", false },
    { "[1, //", false },
    { "tru", false },
    { "-", false },
    { "12", true },
    { "{\"a\": 1}", true },
  };

  const size_t page = (size_t) sysconf(_SC_PAGESIZE);

  uint8_t *mem = mmap(NULL, page * 2, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
  ck_assert(mem != MAP_FAILED);
  ck_assert_int_eq(0, mprotect(mem + page, page, PROT_NONE));

  for (size_t i = 0; i < lengthof(cases); i++) {
    const size_t length = strlen(cases[i].text);
    uint8_t *bytes = mem + page - length;
    memcpy(bytes, cases[i].text, length);

    JSONContext *ctx = $(alloc(JSONContext), init);
    Data *data = $$(Data, dataWithConstMemory, bytes, length);

    ident obj = $(ctx, objectFromData, data, 0);
    ck_assert_msg((obj != NULL) == cases[i].parses, "%s", cases[i].text);

    release(obj);
    release(data);
    release(ctx);
  }

  munmap(mem, page * 2);

} END_TEST

int main(int argc, char **argv) {

  if (argc == 2) {
    path = argv[1];
  } else {
    path = "Fixtures/test.json";
  }

  TCase *tcase = tcase_create("Json");
  tcase_add_test(tcase, json);
  tcase_add_test(tcase, json_escaping);
  tcase_add_test(tcase, json_array_toplevel);
  tcase_add_test(tcase, json_struct_properties);
  tcase_add_test(tcase, json_nested_callbacks);
  tcase_add_test(tcase, json_Frag);
  tcase_add_test(tcase, json_object_properties);
  tcase_add_test(tcase, json_lax);
  tcase_add_test(tcase, json_empty_strings);
  tcase_add_test(tcase, json_strict);
  tcase_add_test(tcase, json_bounds);

  Suite *suite = suite_create("Json");
  suite_add_tcase(suite, tcase);

  SRunner *runner = srunner_create(suite);

  srunner_run_all(runner, CK_VERBOSE);
  int failed = srunner_ntests_failed(runner);

  srunner_free(runner);

  return failed;
}
