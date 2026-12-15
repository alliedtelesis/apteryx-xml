/**
 * @file test.c
 * Unit tests for the Apteryx XML Schema
 *
 * Copyright 2016, Allied Telesis Labs New Zealand, Ltd
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 3 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this library. If not, see <http://www.gnu.org/licenses/>
 */
#include <stdlib.h>
#include <stdbool.h>
#include <inttypes.h>
#include <string.h>
#include <stdio.h>
#include <sys/types.h>
#include <unistd.h>
#include <pthread.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <sys/un.h>
#include <sys/poll.h>
#include <assert.h>
#include <lua.h>
#include <lualib.h>
#include <lauxlib.h>
#include <CUnit/CUnit.h>
#include <CUnit/Basic.h>
#define APTERYX_XML_JSON
#include <jansson.h>
#include <apteryx.h>
#include <glib/gstdio.h>
#include "apteryx-xml.h"

#define TEST_PATH           "/test"
#define TEST_ITERATIONS     1000
#define TEST_SCHEMA_PATH    "./models"

static inline uint64_t
get_time_us (void)
{
    struct timeval tv;
    gettimeofday (&tv, NULL);
    return (tv.tv_sec * (uint64_t) 1000000 + tv.tv_usec);
}

static bool
assert_apteryx_empty (void)
{
    GList *paths = apteryx_search ("/");
    GList *iter;
    bool ret = true;
    for (iter = paths; iter; iter = g_list_next (iter))
    {
        char *path = (char *) (iter->data);
        if (strncmp (TEST_PATH, path, strlen (TEST_PATH)) == 0)
        {
            if (ret)
                fprintf (stderr, "\n");
            fprintf (stderr, "ERROR: Node still set: %s\n", path);
            ret = false;
        }
    }
    g_list_free_full (paths, free);
    return ret;
}

static inline unsigned long
_memory_usage (void)
{
    unsigned long memory;
    FILE *f = fopen ("/proc/self/statm", "r");
    CU_ASSERT (1 == fscanf (f, "%*d %ld %*d %*d %*d %*d %*d", &memory)) fclose (f);
    return memory * getpagesize () / 1024;
}

static bool
_run_lua (char *script)
{
    char *buffer = strdup (script);
    lua_State *L;
    char *line;
    int res = -1;

    L = luaL_newstate ();
    luaL_openlibs (L);
    line = strtok (buffer, "\n");
    while (line != NULL)
    {
        res = luaL_loadstring (L, line);
        if (res == 0)
            res = lua_pcall (L, 0, 0, 0);
        if (res != 0)
            fprintf (stderr, "%s\n", lua_tostring (L, -1));
        CU_ASSERT (res == 0);
        line = strtok (NULL, "\n");
    }
    lua_close (L);
    free (buffer);
    return res == 0;
}

void
test_lua_lib_load (void)
{
    CU_ASSERT (_run_lua ("xml = require('apteryx.xml')"));
    CU_ASSERT (assert_apteryx_empty ());
}

void
test_lua_api_load (void)
{
    CU_ASSERT (_run_lua  ("api = require('apteryx.xml').api('" TEST_SCHEMA_PATH "')"));
    CU_ASSERT (assert_apteryx_empty ());
}

void
test_lua_api_set_get (void)
{
    char *value;
    CU_ASSERT (_run_lua
               ("api = require('apteryx.xml').api('" TEST_SCHEMA_PATH "')                  \n"
                "api.test.settings.priority = '1'                                          \n"
                "assert(api.test.settings.priority == '1')                                 \n"));
    value = apteryx_get ("/test/settings/priority");
    CU_ASSERT (g_strcmp0 (value, "1") == 0);
    free (value);
    CU_ASSERT (_run_lua
               ("api = require('apteryx.xml').api('" TEST_SCHEMA_PATH "')                  \n"
                "api.test.settings.priority = nil                                          \n"
                "assert(api.test.settings.priority == nil)                                 \n"));
    CU_ASSERT (assert_apteryx_empty ());
}

void
test_lua_ns_default_set_get (void)
{
    char *value;
    CU_ASSERT (_run_lua
               ("api = require('apteryx.xml').api('" TEST_SCHEMA_PATH "')                  \n"
                "api['test:test'].settings.priority = '1'                                  \n"
                "assert(api['test:test'].settings.priority == '1')                         \n"));
    value = apteryx_get ("/test/settings/priority");
    CU_ASSERT (g_strcmp0 (value, "1") == 0);
    free (value);
    CU_ASSERT (_run_lua
               ("api = require('apteryx.xml').api('" TEST_SCHEMA_PATH "')                  \n"
                "api['test:test'].settings.priority = nil                                  \n"
                "assert(api['test:test'].settings.priority == nil)                         \n"));
    CU_ASSERT (assert_apteryx_empty ());
}


void
test_lua_ns_other_set_get (void)
{
    char *value;
    CU_ASSERT (_run_lua
               ("api = require('apteryx.xml').api('" TEST_SCHEMA_PATH "')                  \n"
                "api['t2:test'].settings.priority = '2'                                    \n"
                "assert(api['t2:test'].settings.priority == '2')                           \n"));
    value = apteryx_get ("/t2:test/settings/priority");
    CU_ASSERT (g_strcmp0 (value, "2") == 0);
    free (value);
    CU_ASSERT (_run_lua
               ("api = require('apteryx.xml').api('" TEST_SCHEMA_PATH "')                  \n"
                "api['t2:test'].settings.priority = nil                                    \n"
                "assert(api['t2:test'].settings.priority == nil)                           \n"));
    CU_ASSERT (assert_apteryx_empty ());
}


void
test_lua_api_list (void)
{
    CU_ASSERT (_run_lua
               ("api = require('apteryx.xml').api('" TEST_SCHEMA_PATH "')                  \n"
                "api.test.animals.animal('hamster').food('banana').type = 'fruit'          \n"
                "assert(api.test.animals.animal('hamster').food('banana').type == 'fruit') \n"
                "api.test.animals.animal('hamster').food('banana').type = nil              \n"
                "assert(api.test.animals.animal('hamster').food('banana').type == nil)     \n"));
    CU_ASSERT (assert_apteryx_empty ());
}


void
test_lua_api_trivial_list (void)
{
    CU_ASSERT (_run_lua
               ("api = require('apteryx.xml').api('" TEST_SCHEMA_PATH "')                  \n"
                "api.test.animals.animal.parrot.toys.toy('puzzles', 'puzzles')             \n"
                "assert(api.test.animals.animal.parrot.toys.toy('puzzles') == 'puzzles')   \n"
                "api.test.animals.animal.parrot.toys.toy('puzzles', nil)                   \n"
                "assert(api.test.animals.animal.parrot.toys.toy('puzzles') == nil)         \n"));
    CU_ASSERT (assert_apteryx_empty ());
}

void
test_lua_api_search (void)
{
    CU_ASSERT (_run_lua
               ("api = require('apteryx.xml').api('" TEST_SCHEMA_PATH "')                  \n"
                "api.test.animals.animal('cat').food('banana').name = 'banana'             \n"
                "api.test.animals.animal('cat').food('orange').name = 'orange'             \n"
                "api.test.animals.animal('cat').food('cabbage').name = 'cabbage'           \n"
                "api.test.animals.animal('dog').food('meat').name = 'meat'                 \n"
                "api.test.animals.animal('dog').food('frog').name = 'frog'                 \n"
                "cats = api.test.animals.animal('cat').food()                              \n"
                "assert(#cats == 3)                                                        \n"
                "dogs = api.test.animals.animal('dog').food()                              \n"
                "assert(#dogs == 2)                                                        \n"
                "api.test.animals.animal('cat').food('banana').name = nil                  \n"
                "api.test.animals.animal('cat').food('orange').name = nil                  \n"
                "api.test.animals.animal('cat').food('cabbage').name = nil                 \n"
                "api.test.animals.animal('dog').food('meat').name = nil                    \n"
                "api.test.animals.animal('dog').food('frog').name = nil                    \n"));
    CU_ASSERT (assert_apteryx_empty ());
}

void
test_lua_load_api_memory (void)
{
    lua_State *L;
    unsigned long before;
    unsigned long after;
    int res = -1;

    before = _memory_usage ();
    L = luaL_newstate ();
    luaL_openlibs (L);
    res =
        luaL_loadstring (L, "apteryx = require('apteryx.xml').api('" TEST_SCHEMA_PATH "')");
    if (res == 0)
        res = lua_pcall (L, 0, 0, 0);
    if (res != 0)
        fprintf (stderr, "%s\n", lua_tostring (L, -1));
    after = _memory_usage ();
    lua_close (L);
    printf ("%ldkb ... ", (after - before));
    CU_ASSERT (res == 0);
}

void
test_lua_load_api_performance (void)
{
    uint64_t start;
    int i;

    start = get_time_us ();
    for (i = 0; i < 10; i++)
    {
        CU_ASSERT (_run_lua
                   ("apteryx = require('apteryx.xml').api('" TEST_SCHEMA_PATH "')"));
    }
    printf ("%" PRIu64 "us ... ", (get_time_us () - start) / 10);
    CU_ASSERT (assert_apteryx_empty ());
}

void
test_lua_api_perf_get ()
{
    lua_State *L;
    uint64_t start;
    int i;

    for (i = 0; i < TEST_ITERATIONS; i++)
    {
        char *path = NULL;
        CU_ASSERT (asprintf (&path, TEST_PATH "/animals/animal/%d/name", i) > 0);
        apteryx_set (path, "private");
        free (path);
    }
    L = luaL_newstate ();
    luaL_openlibs (L);
    CU_ASSERT (luaL_loadstring
               (L, "apteryx = require('apteryx.xml').api('" TEST_SCHEMA_PATH "')") == 0);
    CU_ASSERT (lua_pcall (L, 0, 0, 0) == 0);
    start = get_time_us ();
    for (i = 0; i < TEST_ITERATIONS; i++)
    {
        char *cmd = NULL;
        int res;
        CU_ASSERT (asprintf (&cmd, "assert(apteryx.test.animals.animal('%d').name == 'private')", i) >
                   0);
        res = luaL_loadstring (L, cmd);
        if (res == 0)
            res = lua_pcall (L, 0, 0, 0);
        if (res != 0)
            fprintf (stderr, "%s\n", lua_tostring (L, -1));
        if (res != 0)
            goto exit;
        free (cmd);
    }
    printf ("%" PRIu64 "us ... ", (get_time_us () - start) / TEST_ITERATIONS);
  exit:
    lua_close (L);
    for (i = 0; i < TEST_ITERATIONS; i++)
    {
        char *path = NULL;
        CU_ASSERT (asprintf (&path, TEST_PATH "/animals/animal/%d/name", i) > 0);
        CU_ASSERT (apteryx_set (path, NULL));
        free (path);
    }
    CU_ASSERT (assert_apteryx_empty ());
}

void
test_lua_api_perf_set ()
{
    lua_State *L;
    uint64_t start;
    int i;

    L = luaL_newstate ();
    luaL_openlibs (L);
    CU_ASSERT (luaL_loadstring
               (L, "apteryx = require('apteryx.xml').api('" TEST_SCHEMA_PATH "')") == 0);
    CU_ASSERT (lua_pcall (L, 0, 0, 0) == 0);
    start = get_time_us ();
    for (i = 0; i < TEST_ITERATIONS; i++)
    {
        char *cmd = NULL;
        int res;
        CU_ASSERT (asprintf (&cmd, "apteryx.test.animals.animal('%d').name = 'private'", i) > 0);
        res = luaL_loadstring (L, cmd);
        if (res == 0)
            res = lua_pcall (L, 0, 0, 0);
        if (res != 0)
            fprintf (stderr, "%s\n", lua_tostring (L, -1));
        if (res != 0)
            goto exit;
        free (cmd);
    }
    printf ("%" PRIu64 "us ... ", (get_time_us () - start) / TEST_ITERATIONS);
  exit:
    lua_close (L);
    for (i = 0; i < TEST_ITERATIONS; i++)
    {
        char *path = NULL;
        CU_ASSERT (asprintf (&path, TEST_PATH "/animals/animal/%d/name", i) > 0);
        CU_ASSERT (apteryx_set (path, NULL));
        free (path);
    }
    CU_ASSERT (assert_apteryx_empty ());
}

/* Does the tree contain this path (relative to the root node's own name)? */
static bool
tree_has_path (GNode *root, const char *path)
{
    char **parts = g_strsplit (path, "/", -1);
    GNode *node = root;
    bool found = root != NULL;

    for (int i = 0; found && parts[i]; i++)
    {
        if (!parts[i][0])
            continue;
        node = apteryx_find_child (node, parts[i]);
        found = node != NULL;
    }
    g_strfreev (parts);
    return found;
}

void
test_schema_names (void)
{
    const char *json_in = "{\"object\":[{\"name\":\"my_obj-1\",\"top_container\":"
                          "{\"inner_container\":{\"conf\":{\"enabled\":true}}}}]}";
    const char *path_in = "/test/objects/object/my_obj-1/top_container/inner_container/conf/enabled";
    int flags = SCH_F_JSON_ARRAYS | SCH_F_JSON_TYPES;
    sch_instance *schema = sch_load (TEST_SCHEMA_PATH);
    sch_node *objects;
    sch_node *rschema = NULL;
    json_t *in;
    GNode *tree;

    CU_ASSERT (schema != NULL);
    if (!schema)
        return;
    objects = sch_lookup (schema, "/test/objects");
    CU_ASSERT (objects != NULL);
    in = json_loads (json_in, 0, NULL);

    /* Schema names are used for nodes, list keys are left alone */
    tree = sch_json_to_gnode (schema, objects, in, flags);
    CU_ASSERT (tree != NULL);
    CU_ASSERT (tree_has_path (tree, "/object/my_obj-1/top-container/inner-container/conf/enabled"));
    CU_ASSERT (!tree_has_path (tree, "/object/my_obj-1/top_container"));
    CU_ASSERT (tree_has_path (tree, "/object/my_obj-1/name"));
    apteryx_free_tree (tree);
    json_decref (in);

    /* Same for paths */
    tree = sch_path_to_gnode (schema, NULL, path_in, 0, &rschema);
    CU_ASSERT (tree != NULL);
    CU_ASSERT (tree_has_path (tree, "/objects/object/my_obj-1/top-container/inner-container/conf/enabled"));
    CU_ASSERT (!tree_has_path (tree, "/objects/object/my_obj-1/top_container"));
    apteryx_free_tree (tree);

    /* And queries */
    tree = sch_path_to_query (schema, NULL, "/test/objects/object/my_obj-1/top_container", 0);
    CU_ASSERT (tree != NULL);
    CU_ASSERT (tree_has_path (tree, "/objects/object/my_obj-1/top-container"));
    apteryx_free_tree (tree);

    /* Names that already match are unchanged */
    rschema = NULL;
    tree = sch_path_to_gnode (schema, NULL, "/test/objects/object/x/name", 0, &rschema);
    CU_ASSERT (tree_has_path (tree, "/objects/object/x/name"));
    apteryx_free_tree (tree);

    sch_free (schema);
}

void
test_json_readonly_nodes (void)
{
    sch_instance *schema = sch_load (TEST_SCHEMA_PATH);
    sch_node *settings, *state;
    json_t *in;
    GNode *tree;

    CU_ASSERT (schema != NULL);
    if (!schema)
        return;
    settings = sch_lookup (schema, "/test/settings");
    CU_ASSERT (settings != NULL);
    in = json_loads ("{\"readonly\":\"yes\"}", 0, NULL);

    /* Read-only (state) nodes are not writable by default */
    tree = sch_json_to_gnode (schema, settings, in, SCH_F_JSON_TYPES);
    CU_ASSERT (tree == NULL);
    CU_ASSERT (sch_last_err () == SCH_E_NOTWRITABLE);

    /* But can be when the data is from the source of the state */
    tree = sch_json_to_gnode (schema, settings, in, SCH_F_JSON_TYPES | SCH_F_ALLOW_READONLY);
    CU_ASSERT (tree != NULL);
    CU_ASSERT (tree_has_path (tree, "/readonly"));
    apteryx_free_tree (tree);
    json_decref (in);

    /* A read-only leaf-list too: its access is on its * node */
    state = sch_lookup (schema, "/test/state");
    CU_ASSERT (state != NULL);
    in = json_loads ("{\"romembers\":[\"a\",\"b\"]}", 0, NULL);
    tree = sch_json_to_gnode (schema, state, in, SCH_F_JSON_TYPES | SCH_F_JSON_ARRAYS);
    CU_ASSERT (tree == NULL);
    CU_ASSERT (sch_last_err () == SCH_E_NOTWRITABLE);
    tree = sch_json_to_gnode (schema, state, in, SCH_F_JSON_TYPES | SCH_F_JSON_ARRAYS |
                              SCH_F_ALLOW_READONLY);
    CU_ASSERT (tree != NULL);
    CU_ASSERT (tree_has_path (tree, "/romembers/a"));
    apteryx_free_tree (tree);
    json_decref (in);

    sch_free (schema);
}

void
test_json_list_keys (void)
{
    sch_instance *schema = sch_load (TEST_SCHEMA_PATH);
    sch_node *test;
    json_t *in;
    GNode *tree;

    CU_ASSERT (schema != NULL);
    if (!schema)
        return;
    test = sch_lookup (schema, "/test");
    CU_ASSERT (test != NULL);

    /* An entry of a list with two keys is keyed by both */
    in = json_loads ("{\"friends\":[{\"name\":\"bob\",\"age\":10}]}", 0, NULL);
    tree = sch_json_to_gnode (schema, test, in, SCH_F_JSON_TYPES);
    CU_ASSERT (tree_has_path (tree, "/friends/bob_10"));
    apteryx_free_tree (tree);
    json_decref (in);

    /* ... even when the first is empty */
    in = json_loads ("{\"friends\":[{\"name\":\"\",\"age\":10}]}", 0, NULL);
    tree = sch_json_to_gnode (schema, test, in, SCH_F_JSON_TYPES);
    CU_ASSERT (tree_has_path (tree, "/friends/_10"));
    apteryx_free_tree (tree);
    json_decref (in);

    sch_free (schema);
}

void
test_pattern_alternatives (void)
{
    sch_instance *schema = sch_load (TEST_SCHEMA_PATH);
    sch_node *node;

    CU_ASSERT (schema != NULL);
    if (!schema)
        return;
    node = sch_lookup (schema, "/test/patterns/alternatives");
    CU_ASSERT (node != NULL);

    /* The whole value matches one of the alternatives */
    CU_ASSERT (sch_validate_pattern (node, "123"));
    CU_ASSERT (sch_validate_pattern (node, "abc"));
    CU_ASSERT (!sch_validate_pattern (node, "123abc"));
    CU_ASSERT (!sch_validate_pattern (node, "123!"));
    CU_ASSERT (!sch_validate_pattern (node, "!abc"));

    sch_free (schema);
}

/* Write a file in a directory */
static void
write_test_file (const char *dir, const char *name, const char *contents)
{
    gchar *path = g_build_filename (dir, name, NULL);
    CU_ASSERT (g_file_set_contents (path, contents, -1, NULL));
    g_free (path);
}

static void
remove_test_dir (const char *dir)
{
    GDir *d = g_dir_open (dir, 0, NULL);
    const char *name;

    while (d && (name = g_dir_read_name (d)))
    {
        gchar *path = g_build_filename (dir, name, NULL);
        g_remove (path);
        g_free (path);
    }
    if (d)
        g_dir_close (d);
    g_rmdir (dir);
}

#define FEAT_MODULE_START(model, prefix) \
    "<?xml version='1.0' encoding='UTF-8'?>\n" \
    "<MODULE xmlns=\"http://test.com/ns/yang/" model "\"\n" \
    "        xmlns:xsi=\"http://www.w3.org/2001/XMLSchema-instance\"\n" \
    "        model=\"" model "\" prefix=\"" prefix "\" organization=\"Test Ltd\"\n" \
    "        version=\"2026-12-09\" features=\"built-in\">\n"

static const char *feat_model =
    FEAT_MODULE_START ("feat", "ft")
    "  <NODE name=\"feat\" help=\"features\">\n"
    "    <NODE name=\"plain\" mode=\"rw\" help=\"no if-feature\"/>\n"
    "    <NODE name=\"one\" if-feature=\"one\" mode=\"rw\" help=\"one\"/>\n"
    "    <NODE name=\"prefixed\" if-feature=\"ft:one\" mode=\"rw\" help=\"one, prefixed\"/>\n"
    "    <NODE name=\"not-one\" if-feature=\"not one\" mode=\"rw\" help=\"not one\"/>\n"
    "    <NODE name=\"one-and-two\" if-feature=\"one and two\" mode=\"rw\" help=\"both\"/>\n"
    "    <NODE name=\"one-or-two\" if-feature=\"one or two\" mode=\"rw\" help=\"either\"/>\n"
    "    <NODE name=\"grouped\" if-feature=\"(two or three) and not(four)\" mode=\"rw\" help=\"grouped\"/>\n"
    "    <NODE name=\"two\" if-feature=\"two\" help=\"two\">\n"
    "      <NODE name=\"leaf\" mode=\"rw\" help=\"inside two\"/>\n"
    "    </NODE>\n"
    "    <NODE name=\"time\" if-feature=\"time\" mode=\"rw\" help=\"not one-time\"/>\n"
    "  </NODE>\n"
    "</MODULE>\n";

static const char *gated_model =
    FEAT_MODULE_START ("gated", "gt")
    "  <NODE name=\"gated\" if-feature=\"gated\" help=\"all of it\">\n"
    "    <NODE name=\"leaf\" mode=\"rw\" help=\"leaf\"/>\n"
    "  </NODE>\n"
    "</MODULE>\n";

static const char *declared_model =
    "<?xml version='1.0' encoding='UTF-8'?>\n"
    "<MODULE xmlns=\"http://test.com/ns/yang/declared\"\n"
    "        model=\"declared\" prefix=\"dc\" version=\"2026-12-09\"\n"
    "        features=\"five,one,six\">\n"
    "  <NODE name=\"declared\" help=\"declared\">\n"
    "    <NODE name=\"one\" if-feature=\"one\" mode=\"rw\" help=\"one\"/>\n"
    "    <NODE name=\"other\" if-feature=\"ft:two\" mode=\"rw\" help=\"another module's\"/>\n"
    "  </NODE>\n"
    "</MODULE>\n";

/* A table of modules and their features, as sch_load_modules takes, from
 * "model=feature,feature model=..." */
static GHashTable *
modules_table (const char *spec)
{
    GHashTable *modules = g_hash_table_new_full (g_str_hash, g_str_equal, g_free,
                                                 (GDestroyNotify) g_hash_table_destroy);
    gchar **items = g_strsplit (spec, " ", -1);

    for (int i = 0; items[i]; i++)
    {
        gchar **parts = g_strsplit (items[i], "=", 2);
        GHashTable *features = g_hash_table_new_full (g_str_hash, g_str_equal, g_free, NULL);
        gchar **names = g_strsplit (parts[1] ? parts[1] : "", ",", -1);

        for (int j = 0; names[j]; j++)
        {
            if (names[j][0])
                g_hash_table_add (features, g_strdup (names[j]));
        }
        g_hash_table_insert (modules, g_strdup (parts[0]), features);
        g_strfreev (names);
        g_strfreev (parts);
    }
    g_strfreev (items);
    return modules;
}

static sch_instance *
load_modules (const char *dir, const char *spec)
{
    GHashTable *modules = modules_table (spec);
    sch_instance *schema = sch_load_modules (dir, modules);

    g_hash_table_destroy (modules);
    return schema;
}

static const char *
model_features (sch_instance *schema, const char *model)
{
    for (GList *iter = sch_get_loaded_models (schema); iter; iter = iter->next)
    {
        sch_loaded_model *loaded = iter->data;
        if (g_strcmp0 (loaded->model, model) == 0)
            return loaded->features ? loaded->features : "";
    }
    return NULL;
}

void
test_schema_load_modules (void)
{
    gchar *dir = g_dir_make_tmp ("features-XXXXXX", NULL);
    sch_instance *schema;

    CU_ASSERT (dir != NULL);
    if (!dir)
        return;
    write_test_file (dir, "feat.xml", feat_model);
    write_test_file (dir, "gated.xml", gated_model);
    write_test_file (dir, "declared.xml", declared_model);
    write_test_file (dir, "native.xml",
                     "<?xml version='1.0' encoding='UTF-8'?>\n"
                     "<MODULE xmlns=\"https://github.com/alliedtelesis/apteryx\">\n"
                     "  <NODE name=\"native\" mode=\"rw\" help=\"in no model\"/>\n"
                     "</MODULE>\n");

    /* Each module with the features of it enabled */
    schema = load_modules (dir, "feat=one,two gated=gated declared=one");
    CU_ASSERT (schema != NULL);
    CU_ASSERT (sch_has_features (schema));
    CU_ASSERT (sch_lookup (schema, "/feat/plain") != NULL);
    CU_ASSERT (sch_lookup (schema, "/feat/one") != NULL);
    CU_ASSERT (sch_lookup (schema, "/feat/prefixed") != NULL);
    CU_ASSERT (sch_lookup (schema, "/feat/not-one") == NULL);
    CU_ASSERT (sch_lookup (schema, "/feat/one-and-two") != NULL);
    CU_ASSERT (sch_lookup (schema, "/feat/one-or-two") != NULL);
    CU_ASSERT (sch_lookup (schema, "/feat/grouped") != NULL);
    CU_ASSERT (sch_lookup (schema, "/feat/two/leaf") != NULL);
    CU_ASSERT (sch_lookup (schema, "/feat/time") == NULL);
    CU_ASSERT (sch_lookup (schema, "/gated/leaf") != NULL);
    /* Each model lists the enabled features it declares or uses */
    CU_ASSERT_STRING_EQUAL (model_features (schema, "feat"), "one,two");
    CU_ASSERT_STRING_EQUAL (model_features (schema, "gated"), "gated");
    /* Another module's feature is not listed for this one */
    CU_ASSERT (sch_lookup (schema, "/declared/other") != NULL);
    CU_ASSERT_STRING_EQUAL (model_features (schema, "declared"), "one");
    sch_free (schema);

    /* A model lists the enabled features it declares, used or not */
    schema = load_modules (dir, "declared=five,one feat=built-in,one");
    CU_ASSERT_STRING_EQUAL (model_features (schema, "declared"), "five,one");
    CU_ASSERT_STRING_EQUAL (model_features (schema, "feat"), "built-in,one");
    sch_free (schema);
    schema = load_modules (dir, "declared=six feat=built-in");
    CU_ASSERT_STRING_EQUAL (model_features (schema, "declared"), "six");
    CU_ASSERT_STRING_EQUAL (model_features (schema, "feat"), "built-in");
    sch_free (schema);

    /* A feature is enabled only in the module it is listed for */
    schema = load_modules (dir, "feat=three gated=one");
    CU_ASSERT (schema != NULL);
    CU_ASSERT (sch_lookup (schema, "/feat/one") == NULL);
    CU_ASSERT (sch_lookup (schema, "/feat/not-one") != NULL);
    CU_ASSERT (sch_lookup (schema, "/feat/one-or-two") == NULL);
    CU_ASSERT (sch_lookup (schema, "/feat/grouped") != NULL);
    CU_ASSERT (sch_lookup (schema, "/feat/two") == NULL);
    CU_ASSERT_STRING_EQUAL (model_features (schema, "feat"), "three");
    /* A model with nothing left is left out */
    CU_ASSERT (sch_lookup (schema, "/gated") == NULL);
    CU_ASSERT (model_features (schema, "gated") == NULL);
    sch_free (schema);

    /* "not" applies to the group that follows */
    schema = load_modules (dir, "feat=three,four");
    CU_ASSERT (sch_lookup (schema, "/feat/grouped") == NULL);
    sch_free (schema);

    /* A module that is not listed is not loaded */
    schema = load_modules (dir, "feat");
    CU_ASSERT (sch_lookup (schema, "/feat/plain") != NULL);
    CU_ASSERT (sch_lookup (schema, "/feat/one") == NULL);
    CU_ASSERT (sch_lookup (schema, "/declared") == NULL);
    CU_ASSERT (model_features (schema, "declared") == NULL);
    /* What is in no model is loaded, as a YANG library cannot list it */
    CU_ASSERT (sch_lookup (schema, "/native") != NULL);
    CU_ASSERT_STRING_EQUAL (model_features (schema, "feat"), "");
    sch_free (schema);

    /* No table: every module, with every feature */
    schema = sch_load_modules (dir, NULL);
    CU_ASSERT (schema != NULL);
    CU_ASSERT (!sch_has_features (schema));
    CU_ASSERT (sch_lookup (schema, "/feat/one") != NULL);
    CU_ASSERT (sch_lookup (schema, "/feat/not-one") == NULL);
    CU_ASSERT (sch_lookup (schema, "/feat/grouped") == NULL);
    CU_ASSERT (sch_lookup (schema, "/gated/leaf") != NULL);
    CU_ASSERT_STRING_EQUAL (model_features (schema, "feat"), "built-in,four,one,three,time,two");
    CU_ASSERT_STRING_EQUAL (model_features (schema, "declared"), "five,one,six");
    sch_free (schema);

    remove_test_dir (dir);
    g_free (dir);
}

static GNode *
tree_child (GNode *node, const char *path)
{
    gchar **names = g_strsplit (path, "/", -1);

    for (int i = 0; node && names[i]; i++)
    {
        GNode *c;
        for (c = node->children; c && g_strcmp0 (APTERYX_NAME (c), names[i]) != 0; c = c->next)
            ;
        node = c;
    }
    g_strfreev (names);
    return node;
}

static const char *
tree_value (GNode *node, const char *path)
{
    node = tree_child (node, path);
    return node && APTERYX_HAS_VALUE (node) ? APTERYX_VALUE (node) : NULL;
}

void
test_schema_yang_library (void)
{
    gchar *dir = g_dir_make_tmp ("features-XXXXXX", NULL);
    sch_instance *schema;
    sch_instance *again;
    GHashTable *modules;
    GNode *library;
    GNode *other;

    CU_ASSERT (dir != NULL);
    if (!dir)
        return;
    write_test_file (dir, "feat.xml", feat_model);
    write_test_file (dir, "gated.xml", gated_model);
    write_test_file (dir, "declared.xml", declared_model);

    /* The modules loaded, with their enabled features */
    schema = load_modules (dir, "feat=one,two declared=five");
    library = sch_yang_library_create (schema);
    CU_ASSERT_STRING_EQUAL (APTERYX_NAME (library), SCH_YANG_LIBRARY_PATH);
    CU_ASSERT_STRING_EQUAL (tree_value (library, "module-set/common/module/feat/name"), "feat");
    CU_ASSERT_STRING_EQUAL (tree_value (library, "module-set/common/module/feat/revision"),
                            "2026-12-09");
    CU_ASSERT_STRING_EQUAL (tree_value (library, "module-set/common/module/feat/namespace"),
                            "http://test.com/ns/yang/feat");
    CU_ASSERT_STRING_EQUAL (tree_value (library, "module-set/common/module/feat/feature/one"), "one");
    CU_ASSERT_STRING_EQUAL (tree_value (library, "module-set/common/module/feat/feature/two"), "two");
    CU_ASSERT (tree_child (library, "module-set/common/module/feat/feature/three") == NULL);
    CU_ASSERT_STRING_EQUAL (tree_value (library, "module-set/common/module/declared/feature/five"),
                            "five");
    CU_ASSERT (tree_child (library, "module-set/common/module/gated") == NULL);
    CU_ASSERT_STRING_EQUAL (tree_value (library, "datastore/ietf-datastores:running/schema"), "common");
    CU_ASSERT_STRING_EQUAL (tree_value (library, "schema/common/module-set/common"), "common");
    CU_ASSERT (tree_value (library, "content-id") != NULL);

    /* What it lists loads the same modules, with the same content-id */
    modules = sch_yang_library_modules (library);
    CU_ASSERT (modules != NULL);
    CU_ASSERT (g_hash_table_size (modules) == 2);
    CU_ASSERT (g_hash_table_contains (g_hash_table_lookup (modules, "feat"), "two"));
    again = sch_load_modules (dir, modules);
    other = sch_yang_library_create (again);
    CU_ASSERT_STRING_EQUAL (tree_value (other, "content-id"), tree_value (library, "content-id"));
    apteryx_free_tree (other);
    sch_free (again);
    g_hash_table_destroy (modules);
    sch_free (schema);

    /* Other features, another content-id */
    schema = load_modules (dir, "feat=one declared=five");
    other = sch_yang_library_create (schema);
    CU_ASSERT_STRING_NOT_EQUAL (tree_value (other, "content-id"), tree_value (library, "content-id"));
    apteryx_free_tree (other);
    sch_free (schema);

    /* No modules listed */
    other = APTERYX_NODE (NULL, g_strdup (SCH_YANG_LIBRARY_PATH));
    CU_ASSERT (sch_yang_library_modules (other) == NULL);
    apteryx_free_tree (other);

    apteryx_free_tree (library);
    remove_test_dir (dir);
    g_free (dir);
}

void
test_schema_modules_with_features (void)
{
    gchar *dir = g_dir_make_tmp ("features-XXXXXX", NULL);
    const char *features[] = { "one", "declared:six", "feat:built-in", "gated:one", NULL };
    sch_instance *all;
    sch_instance *schema;
    GHashTable *modules;

    CU_ASSERT (dir != NULL);
    if (!dir)
        return;
    write_test_file (dir, "feat.xml", feat_model);
    write_test_file (dir, "gated.xml", gated_model);
    write_test_file (dir, "declared.xml", declared_model);
    all = sch_load (dir);

    /* "name" in every module that declares it, "module:name" only in that one */
    modules = sch_modules_with_features (all, features);
    CU_ASSERT (g_hash_table_size (modules) == 3);
    CU_ASSERT (g_hash_table_contains (g_hash_table_lookup (modules, "feat"), "one"));
    CU_ASSERT (g_hash_table_contains (g_hash_table_lookup (modules, "feat"), "built-in"));
    CU_ASSERT (!g_hash_table_contains (g_hash_table_lookup (modules, "feat"), "two"));
    CU_ASSERT (g_hash_table_contains (g_hash_table_lookup (modules, "declared"), "one"));
    CU_ASSERT (g_hash_table_contains (g_hash_table_lookup (modules, "declared"), "six"));
    CU_ASSERT (!g_hash_table_contains (g_hash_table_lookup (modules, "declared"), "five"));
    /* gated does not declare "one" */
    CU_ASSERT (g_hash_table_size (g_hash_table_lookup (modules, "gated")) == 0);
    schema = sch_load_modules (dir, modules);
    CU_ASSERT (sch_lookup (schema, "/feat/one") != NULL);
    CU_ASSERT (sch_lookup (schema, "/feat/two") == NULL);
    CU_ASSERT (sch_lookup (schema, "/gated") == NULL);
    sch_free (schema);
    g_hash_table_destroy (modules);

    /* No list: every feature each declares */
    modules = sch_modules_with_features (all, NULL);
    CU_ASSERT (g_hash_table_contains (g_hash_table_lookup (modules, "gated"), "gated"));
    CU_ASSERT (g_hash_table_contains (g_hash_table_lookup (modules, "declared"), "five"));
    g_hash_table_destroy (modules);

    sch_free (all);
    remove_test_dir (dir);
    g_free (dir);
}

void
test_schema_yang_library_changes (void)
{
    gchar *dir = g_dir_make_tmp ("features-XXXXXX", NULL);
    sch_instance *schema;
    GNode *before;
    GNode *after;
    GNode *changes;

    CU_ASSERT (dir != NULL);
    if (!dir)
        return;
    write_test_file (dir, "feat.xml", feat_model);
    write_test_file (dir, "gated.xml", gated_model);
    write_test_file (dir, "declared.xml", declared_model);
    schema = load_modules (dir, "feat=one,two gated=gated declared=five");
    before = sch_yang_library_create (schema);
    sch_free (schema);
    schema = load_modules (dir, "feat=one,three declared=five");
    after = sch_yang_library_create (schema);
    sch_free (schema);

    /* None, all of it */
    changes = sch_yang_library_changes (NULL, after);
    CU_ASSERT_STRING_EQUAL (tree_value (changes, "module-set/common/module/feat/feature/three"), "three");
    CU_ASSERT_STRING_EQUAL (tree_value (changes, "datastore/ietf-datastores:running/schema"), "common");
    CU_ASSERT_STRING_EQUAL (tree_value (changes, "content-id"), tree_value (after, "content-id"));
    apteryx_free_tree (changes);

    /* The same, nothing */
    CU_ASSERT (sch_yang_library_changes (after, after) == NULL);

    /* What is new or different, and empty values for what is gone */
    changes = sch_yang_library_changes (before, after);
    CU_ASSERT_STRING_EQUAL (tree_value (changes, "module-set/common/module/feat/feature/three"), "three");
    CU_ASSERT_STRING_EQUAL (tree_value (changes, "module-set/common/module/feat/feature/two"), "");
    CU_ASSERT (tree_child (changes, "module-set/common/module/feat/feature/one") == NULL);
    CU_ASSERT (tree_child (changes, "module-set/common/module/feat/name") == NULL);
    CU_ASSERT_STRING_EQUAL (tree_value (changes, "module-set/common/module/gated/name"), "");
    CU_ASSERT_STRING_EQUAL (tree_value (changes, "module-set/common/module/gated/feature/gated"), "");
    CU_ASSERT (tree_child (changes, "module-set/common/module/declared") == NULL);
    CU_ASSERT (tree_child (changes, "datastore") == NULL);
    CU_ASSERT_STRING_EQUAL (tree_value (changes, "content-id"), tree_value (after, "content-id"));
    apteryx_free_tree (changes);

    apteryx_free_tree (before);
    apteryx_free_tree (after);
    remove_test_dir (dir);
    g_free (dir);
}

void
test_schema_ref (void)
{
    sch_instance *schema = sch_load (TEST_SCHEMA_PATH);

    CU_ASSERT (schema != NULL);
    if (!schema)
        return;
    /* A reference keeps the schema after the first sch_free */
    CU_ASSERT (sch_ref (schema) == schema);
    sch_free (schema);
    CU_ASSERT (sch_lookup (schema, "/test/settings") != NULL);
    sch_free (schema);
}

/* Run apteryx-yang-library on the models in a directory, giving its exit
 * status, and what it printed (if out) */
static int
run_yang_library_tool (const char *dir, const char *args, gchar **out)
{
    gchar *cmd = g_strdup_printf ("./apteryx-yang-library -m %s %s", dir, args);
    gchar *output = NULL;
    gint status = -1;
    bool ran = g_spawn_command_line_sync (cmd, &output, NULL, &status, NULL);

    g_free (cmd);
    if (out)
        *out = output ? g_strchomp (output) : NULL;
    else
        g_free (output);
    return ran && WIFEXITED (status) ? WEXITSTATUS (status) : -1;
}

#define TOOL_MODULE "/yang-library/module-set/common/module/"

/* A directory with the models the tool tests use, and no YANG library */
static gchar *
yang_library_tool_setup (void)
{
    gchar *dir = g_dir_make_tmp ("features-XXXXXX", NULL);

    if (dir)
    {
        write_test_file (dir, "feat.xml", feat_model);
        write_test_file (dir, "gated.xml", gated_model);
        write_test_file (dir, "declared.xml", declared_model);
    }
    apteryx_prune (SCH_YANG_LIBRARY_PATH);
    return dir;
}

static void
yang_library_tool_teardown (gchar *dir)
{
    apteryx_prune (SCH_YANG_LIBRARY_PATH);
    remove_test_dir (dir);
    g_free (dir);
}

void
test_yang_library_tool_write (void)
{
    gchar *dir = yang_library_tool_setup ();
    gchar *id = NULL;
    gchar *value;

    CU_ASSERT (dir != NULL);
    if (!dir)
        return;

    /* "name" in every module that declares it; a module left empty is left out */
    CU_ASSERT (run_yang_library_tool (dir, "one", &id) == 0);
    value = apteryx_get (SCH_YANG_LIBRARY_CONTENT_ID);
    CU_ASSERT (id && value && strcmp (id, value) == 0);
    free (value);
    CU_ASSERT (apteryx_has_value (TOOL_MODULE "feat/feature/one"));
    CU_ASSERT (apteryx_has_value (TOOL_MODULE "declared/feature/one"));
    CU_ASSERT (!apteryx_has_value (TOOL_MODULE "feat/feature/two"));
    CU_ASSERT (!apteryx_has_value (TOOL_MODULE "declared/feature/five"));
    CU_ASSERT (!apteryx_has_value (TOOL_MODULE "gated/name"));
    value = apteryx_get ("/yang-library/datastore/ietf-datastores:running/schema");
    CU_ASSERT (value && strcmp (value, "common") == 0);
    free (value);
    g_free (id);

    yang_library_tool_teardown (dir);
}

void
test_yang_library_tool_module_feature (void)
{
    gchar *dir = yang_library_tool_setup ();

    CU_ASSERT (dir != NULL);
    if (!dir)
        return;

    /* "module:name" only in that module */
    CU_ASSERT (run_yang_library_tool (dir, "feat:one declared:six", NULL) == 0);
    CU_ASSERT (apteryx_has_value (TOOL_MODULE "feat/feature/one"));
    CU_ASSERT (!apteryx_has_value (TOOL_MODULE "declared/feature/one"));
    CU_ASSERT (apteryx_has_value (TOOL_MODULE "declared/feature/six"));

    yang_library_tool_teardown (dir);
}

void
test_yang_library_tool_every_feature (void)
{
    gchar *dir = yang_library_tool_setup ();

    CU_ASSERT (dir != NULL);
    if (!dir)
        return;

    /* None named: every feature of every module */
    CU_ASSERT (run_yang_library_tool (dir, "", NULL) == 0);
    CU_ASSERT (apteryx_has_value (TOOL_MODULE "feat/feature/one"));
    CU_ASSERT (apteryx_has_value (TOOL_MODULE "feat/feature/two"));
    CU_ASSERT (apteryx_has_value (TOOL_MODULE "gated/feature/gated"));
    CU_ASSERT (apteryx_has_value (TOOL_MODULE "declared/feature/five"));

    yang_library_tool_teardown (dir);
}

void
test_yang_library_tool_exclude (void)
{
    gchar *dir = yang_library_tool_setup ();

    CU_ASSERT (dir != NULL);
    if (!dir)
        return;

    CU_ASSERT (run_yang_library_tool (dir, "-x feat -x gated", NULL) == 0);
    CU_ASSERT (!apteryx_has_value (TOOL_MODULE "feat/name"));
    CU_ASSERT (!apteryx_has_value (TOOL_MODULE "gated/name"));
    CU_ASSERT (apteryx_has_value (TOOL_MODULE "declared/name"));

    yang_library_tool_teardown (dir);
}

void
test_yang_library_tool_changes (void)
{
    gchar *dir = yang_library_tool_setup ();
    gchar *first = NULL;
    gchar *again = NULL;
    gchar *other = NULL;
    uint64_t ts;

    CU_ASSERT (dir != NULL);
    if (!dir)
        return;

    CU_ASSERT (run_yang_library_tool (dir, "one two gated", &first) == 0);
    ts = apteryx_timestamp (SCH_YANG_LIBRARY_PATH);
    CU_ASSERT (ts != 0);

    /* The same: nothing is written */
    CU_ASSERT (run_yang_library_tool (dir, "one two gated", &again) == 0);
    CU_ASSERT (first && again && strcmp (first, again) == 0);
    CU_ASSERT (apteryx_timestamp (SCH_YANG_LIBRARY_PATH) == ts);

    /* Different: what changed, with what is gone removed */
    CU_ASSERT (run_yang_library_tool (dir, "one", &other) == 0);
    CU_ASSERT (first && other && strcmp (first, other) != 0);
    CU_ASSERT (apteryx_timestamp (SCH_YANG_LIBRARY_PATH) != ts);
    CU_ASSERT (apteryx_has_value (TOOL_MODULE "feat/feature/one"));
    CU_ASSERT (!apteryx_has_value (TOOL_MODULE "feat/feature/two"));
    CU_ASSERT (!apteryx_has_value (TOOL_MODULE "gated/name"));
    CU_ASSERT (!apteryx_has_value (TOOL_MODULE "gated/feature/gated"));
    g_free (first);
    g_free (again);
    g_free (other);

    yang_library_tool_teardown (dir);
}

void
test_yang_library_tool_print (void)
{
    gchar *dir = yang_library_tool_setup ();
    gchar *out = NULL;

    CU_ASSERT (dir != NULL);
    if (!dir)
        return;

    /* -n prints the YANG library, and writes nothing */
    CU_ASSERT (run_yang_library_tool (dir, "-n one", &out) == 0);
    CU_ASSERT (out && strstr (out, "content-id") != NULL);
    CU_ASSERT (out && strstr (out, "feat") != NULL);
    CU_ASSERT (!apteryx_has_value (SCH_YANG_LIBRARY_CONTENT_ID));
    g_free (out);

    yang_library_tool_teardown (dir);
}

void
test_yang_library_tool_errors (void)
{
    gchar *dir = yang_library_tool_setup ();
    gchar *empty;

    CU_ASSERT (dir != NULL);
    if (!dir)
        return;
    empty = g_dir_make_tmp ("features-XXXXXX", NULL);

    /* A bad option, or no models (as when the path is wrong): nothing is
       written, rather than a YANG library with no models */
    CU_ASSERT (run_yang_library_tool (dir, "-q", NULL) == 1);
    CU_ASSERT (run_yang_library_tool ("/nonexistent", "one", NULL) == 1);
    CU_ASSERT (empty && run_yang_library_tool (empty, "one", NULL) == 1);
    CU_ASSERT (!apteryx_has_value (SCH_YANG_LIBRARY_CONTENT_ID));
    if (empty)
        remove_test_dir (empty);
    g_free (empty);

    yang_library_tool_teardown (dir);
}

void
test_conditions_if_feature (void)
{
    sch_instance *schema;

    sch_condition_register (false, false);

    /* Whole names of the features enabled, and only those */
    schema = load_modules (TEST_SCHEMA_PATH, "testing=test-time,dummy");
    CU_ASSERT (schema != NULL);
    CU_ASSERT (sch_process_condition (schema, NULL, "/test/settings/testtime",
                                      "if-feature(test-time)"));
    CU_ASSERT (sch_process_condition (schema, NULL, "/test/settings/testtime",
                                      "if-feature(testing:dummy)"));
    CU_ASSERT (!sch_process_condition (schema, NULL, "/test/settings/testtime",
                                       "if-feature(time)"));
    CU_ASSERT (!sch_process_condition (schema, NULL, "/test/settings/testtime",
                                       "if-feature(dum)"));
    sch_free (schema);

    /* With no table, every feature */
    schema = sch_load (TEST_SCHEMA_PATH);
    CU_ASSERT (sch_process_condition (schema, NULL, "/test/settings/testtime",
                                      "if-feature(magic)"));
    sch_free (schema);
}

void
test_conditions_empty_data (void)
{
    sch_instance *schema = sch_load (TEST_SCHEMA_PATH);
    GNode *root, *cat, *house;

    CU_ASSERT (schema != NULL);
    if (!schema)
        return;
    sch_condition_register (false, false);

    /* A cat's houses (when ../name = 'dog') with only the empty values a replace adds,
     * to delete what is missing, holds no data: its condition is not checked */
    root = APTERYX_NODE (NULL, g_strdup ("/test"));
    cat = APTERYX_NODE (APTERYX_NODE (APTERYX_NODE (root, g_strdup ("animals")),
                                      g_strdup ("animal")), g_strdup ("cat"));
    APTERYX_LEAF (cat, g_strdup ("name"), g_strdup ("cat"));
    house = APTERYX_NODE (APTERYX_NODE (cat, g_strdup ("houses")), g_strdup ("house"));
    APTERYX_LEAF (house, g_strdup ("kennel"), g_strdup (""));
    CU_ASSERT (sch_apply_conditions (schema, NULL, root, 0));

    /* With a value, it is */
    APTERYX_LEAF (house, g_strdup ("hutch"), g_strdup ("hutch"));
    CU_ASSERT (!sch_apply_conditions (schema, NULL, root, 0));
    apteryx_free_tree (root);

    sch_free (schema);
}

void
test_json_keyless_list (void)
{
    const char *json_in = "{\"hops\":[{\"type\":\"ip\",\"address\":\"a\"},"
                          "{\"type\":\"ip\",\"address\":\"b\"},{\"address\":\"c\"}]}";
    sch_instance *schema = sch_load (TEST_SCHEMA_PATH);
    sch_node *test;
    json_t *in;
    GNode *tree;

    CU_ASSERT (schema != NULL);
    if (!schema)
        return;
    test = sch_lookup (schema, "/test");
    CU_ASSERT (test != NULL);
    in = json_loads (json_in, 0, NULL);

    /* A list with an empty key has its entries keyed by their position: none are lost
     * to a repeated first leaf, and none are refused for missing it */
    tree = sch_json_to_gnode (schema, test, in, SCH_F_JSON_ARRAYS | SCH_F_JSON_TYPES);
    CU_ASSERT (tree != NULL);
    CU_ASSERT (tree_has_path (tree, "/hops/0/type"));
    CU_ASSERT (tree_has_path (tree, "/hops/0/address"));
    CU_ASSERT (tree_has_path (tree, "/hops/1/address"));
    CU_ASSERT (tree_has_path (tree, "/hops/2/address"));
    CU_ASSERT (!tree_has_path (tree, "/hops/ip"));
    apteryx_free_tree (tree);
    json_decref (in);

    /* And back, in their order: 12 entries, so "10" and "11" are not before "2" */
    GString *many = g_string_new ("{\"hops\":[");
    for (int i = 0; i < 12; i++)
        g_string_append_printf (many, "%s{\"type\":\"ip\",\"address\":\"%d\"}", i ? "," : "", i);
    g_string_append (many, "]}");
    in = json_loads (many->str, 0, NULL);
    g_string_free (many, true);
    tree = sch_json_to_gnode (schema, test, in, SCH_F_JSON_ARRAYS | SCH_F_JSON_TYPES);
    CU_ASSERT (tree != NULL);
    json_decref (in);
    GNode *hops = apteryx_find_child (tree, "hops");
    CU_ASSERT (hops != NULL);
    json_t *out = hops ? sch_gnode_to_json (schema, sch_lookup (schema, "/test/hops"), hops,
                                            SCH_F_JSON_ARRAYS | SCH_F_JSON_TYPES) : NULL;
    json_t *array = out ? json_object_get (out, "hops") : NULL;
    CU_ASSERT (json_array_size (array) == 12);
    for (size_t i = 0; i < json_array_size (array); i++)
    {
        char expected[8];
        sprintf (expected, "%zu", i);
        const char *address = json_string_value (json_object_get (json_array_get (array, i), "address"));
        CU_ASSERT (g_strcmp0 (address, expected) == 0);
        if (g_strcmp0 (address, expected) != 0)
            printf ("\n  entry %zu is address %s\n", i, address);
    }
    json_decref (out);
    apteryx_free_tree (tree);

    sch_free (schema);
}

void
test_json_empty_lists (void)
{
    const char *json = "{\"settings\":{\"priority\":2,\"users\":[]},"
        "\"animals\":{\"animal\":[{\"name\":\"cat\",\"toys\":{\"toy\":[]}}]}}";
    sch_instance *schema = sch_load (TEST_SCHEMA_PATH);
    GNode *tree, *node;
    json_t *in;

    CU_ASSERT (schema != NULL);
    if (!schema)
        return;

    /* Empty lists and leaf-lists each parse to one unnamed entry */
    in = json_loads (json, 0, NULL);
    tree = sch_json_to_gnode (schema, sch_lookup (schema, "/test"), in,
                              SCH_F_JSON_ARRAYS | SCH_F_JSON_TYPES);
    json_decref (in);
    CU_ASSERT (tree != NULL);
    if (tree)
    {
        CU_ASSERT (g_strcmp0 (APTERYX_NAME (tree), "/") == 0);
        CU_ASSERT (g_node_n_children (tree) == 2);
        CU_ASSERT (g_node_n_children (tree_child (tree, "settings")) == 2);
        CU_ASSERT (g_strcmp0 (tree_value (tree, "settings/priority"), "2") == 0);
        node = tree_child (tree, "settings/users");
        CU_ASSERT (node && g_node_n_children (node) == 1);
        CU_ASSERT (node && node->children->data == NULL && !node->children->children);
        CU_ASSERT (g_node_n_children (tree_child (tree, "animals/animal/cat")) == 2);
        CU_ASSERT (g_strcmp0 (tree_value (tree, "animals/animal/cat/name"), "cat") == 0);
        node = tree_child (tree, "animals/animal/cat/toys/toy");
        CU_ASSERT (node && g_node_n_children (node) == 1);
        CU_ASSERT (node && node->children->data == NULL && !node->children->children);
        apteryx_free_tree (tree);
    }

    sch_free (schema);
}

void
test_traverse_empty_lists (void)
{
    sch_instance *schema = sch_load (TEST_SCHEMA_PATH);
    GNode *tree, *users;
    json_t *in;

    CU_ASSERT (schema != NULL);
    if (!schema)
        return;

    /* An empty list in a replaced container keeps its unnamed entry, and gains nothing */
    in = json_loads ("{\"settings\":{\"priority\":2,\"users\":[]}}", 0, NULL);
    tree = sch_json_to_gnode (schema, sch_lookup (schema, "/test"), in,
                              SCH_F_JSON_ARRAYS | SCH_F_JSON_TYPES);
    json_decref (in);
    CU_ASSERT (tree != NULL);
    if (tree)
    {
        CU_ASSERT (sch_traverse_tree (schema, sch_lookup (schema, "/test"), tree,
                                      SCH_F_ADD_MISSING_NULL));
        users = apteryx_find_child (apteryx_find_child (tree, "settings"), "users");
        CU_ASSERT (users && g_node_n_children (users) == 1);
        CU_ASSERT (users && users->children->data == NULL && !users->children->children);
        apteryx_free_tree (tree);
    }

    sch_free (schema);
}

void
test_traverse_replaced_empty_lists (void)
{
    const char *paths[] = { "/test/settings/users", "/test/animals/animal/cat/toys/toy" };
    sch_instance *schema = sch_load (TEST_SCHEMA_PATH);
    GNode *tree;

    CU_ASSERT (schema != NULL);
    if (!schema)
        return;

    /* A replaced empty list or leaf-list keeps its unnamed entry, and gains nothing */
    for (int i = 0; i < 2; i++)
    {
        tree = APTERYX_NODE (NULL, g_strdup ("/"));
        APTERYX_NODE (tree, NULL);
        sch_traverse_tree (schema, sch_lookup (schema, paths[i]), tree, SCH_F_ADD_MISSING_NULL);
        CU_ASSERT (g_node_n_children (tree) == 1);
        CU_ASSERT (tree->children->data == NULL && !tree->children->children);
        apteryx_free_tree (tree);
    }

    sch_free (schema);
}

void
test_schema_operations (void)
{
    const char *xml = "<?xml version='1.0' encoding='UTF-8'?>\n"
        "<MODULE xmlns=\"http://%s.com/%s\" model=\"%s\" namespace=\"http://%s.com/%s\" prefix=\"%s\">\n"
        "  <NODE name=\"operations\">\n"
        "    <NODE name=\"%s\" mode=\"rwx\"/>\n"
        "  </NODE>\n"
        "</MODULE>\n";
    const char *models[][2] = { { "ma", "reboot" }, { "mb", "restart" } };
    char *dir = g_dir_make_tmp ("schema-XXXXXX", NULL);
    sch_instance *schema;
    sch_node *node;
    char *model;

    CU_ASSERT (dir != NULL);
    if (!dir)
        return;
    for (int i = 0; i < 2; i++)
    {
        const char *m = models[i][0];
        char *file = g_strdup_printf ("%s/%s.xml", dir, m);
        char *contents = g_strdup_printf (xml, m, m, m, m, m, m, models[i][1]);
        CU_ASSERT (g_file_set_contents (file, contents, -1, NULL));
        g_free (contents);
        g_free (file);
    }

    /* The rpcs of both modules are found, each in its own model */
    schema = sch_load (dir);
    CU_ASSERT (schema != NULL);
    node = schema ? sch_lookup (schema, "/operations/ma:reboot") : NULL;
    CU_ASSERT (node != NULL);
    model = node ? sch_model (node, false) : NULL;
    CU_ASSERT (g_strcmp0 (model, "ma") == 0);
    free (model);
    node = schema ? sch_lookup (schema, "/operations/mb:restart") : NULL;
    CU_ASSERT (node != NULL);
    model = node ? sch_model (node, false) : NULL;
    CU_ASSERT (g_strcmp0 (model, "mb") == 0);
    free (model);
    if (schema)
        sch_free (schema);

    for (int i = 0; i < 2; i++)
    {
        char *file = g_strdup_printf ("%s/%s.xml", dir, models[i][0]);
        unlink (file);
        g_free (file);
    }
    rmdir (dir);
    g_free (dir);
}

static int
suite_init (void)
{
    return 0;
}

static int
suite_clean (void)
{
    return 0;
}

/* A path element that is not a list may hold a '[' (SCH_F_XPATH) or an '='
 * (no flags), for example a list key value that contains one. Parsing it
 * must not lose the copy of the text after that character. Run under
 * valgrind to see a loss; the assertions only check the parsed tree.
 * The parser cuts the element at the '[' or '=', so "fred=xxx" is parsed as
 * "fred" and "debug=xxx" as "debug". The tree assertions record that current
 * behaviour, not a requirement. */
#define RESERVED_KEY_TAIL_LEN 10000
void
test_path_key_with_reserved_chars (void)
{
    sch_instance *schema = sch_load (TEST_SCHEMA_PATH);
    char *tail = g_strnfill (RESERVED_KEY_TAIL_LEN, 'x');
    char *path;
    GNode *tree;

    CU_ASSERT (schema != NULL);
    if (!schema)
    {
        g_free (tail);
        return;
    }

    /* '[' in a list key value with SCH_F_XPATH */
    path = g_strdup_printf ("/test/settings/users/fred[%s/name", tail);
    tree = sch_path_to_query (schema, NULL, path, SCH_F_XPATH);
    CU_ASSERT (tree_has_path (tree, "/settings/users/fred/name"));
    apteryx_free_tree (tree);
    g_free (path);

    /* '=' in a list key value with no flags */
    path = g_strdup_printf ("/test/settings/users/fred=%s/name", tail);
    tree = sch_path_to_query (schema, NULL, path, 0);
    CU_ASSERT (tree_has_path (tree, "/settings/users/fred/name"));
    apteryx_free_tree (tree);
    g_free (path);

    /* '[' and '=' in a leaf */
    path = g_strdup_printf ("/test/settings/debug[%s", tail);
    tree = sch_path_to_query (schema, NULL, path, SCH_F_XPATH);
    CU_ASSERT (tree_has_path (tree, "/settings/debug"));
    apteryx_free_tree (tree);
    g_free (path);
    path = g_strdup_printf ("/test/settings/debug=%s", tail);
    tree = sch_path_to_query (schema, NULL, path, 0);
    CU_ASSERT (tree_has_path (tree, "/settings/debug"));
    apteryx_free_tree (tree);
    g_free (path);

    /* '[' and '=' in a name with no schema node (error exit) */
    path = g_strdup_printf ("/test/settings/nosuch[%s", tail);
    tree = sch_path_to_query (schema, NULL, path, SCH_F_XPATH);
    CU_ASSERT (tree == NULL);
    apteryx_free_tree (tree);
    g_free (path);
    path = g_strdup_printf ("/test/settings/nosuch=%s", tail);
    tree = sch_path_to_query (schema, NULL, path, 0);
    CU_ASSERT (tree == NULL);
    apteryx_free_tree (tree);
    g_free (path);

    /* Controls: the predicate or key on the list node itself */
    tree = sch_path_to_query (schema, NULL, "/test/settings/users[name='fred']/name", SCH_F_XPATH);
    CU_ASSERT (tree_has_path (tree, "/settings/users/fred/name"));
    apteryx_free_tree (tree);
    tree = sch_path_to_query (schema, NULL, "/test/settings/users=fred/name", 0);
    CU_ASSERT (tree_has_path (tree, "/settings/users/fred/name"));
    apteryx_free_tree (tree);

    g_free (tail);
    sch_free (schema);
}

/* As above, for the element after a read-only proxy when modifying data,
 * which fails as not writable. */
void
test_path_reserved_chars_not_writable (void)
{
    sch_instance *schema = sch_load (TEST_SCHEMA_PATH);
    char *tail = g_strnfill (RESERVED_KEY_TAIL_LEN, 'x');
    char *path;
    GNode *tree;

    CU_ASSERT (schema != NULL);
    if (!schema)
    {
        g_free (tail);
        return;
    }

    path = g_strdup_printf ("/logical-elements/logical-element-ro/loopy/test[%s/settings/debug", tail);
    tree = sch_path_to_query (schema, NULL, path, SCH_F_XPATH | SCH_F_MODIFY_DATA);
    CU_ASSERT (tree == NULL);
    CU_ASSERT (sch_last_err () == SCH_E_NOTWRITABLE);
    apteryx_free_tree (tree);
    g_free (path);

    path = g_strdup_printf ("/logical-elements/logical-element-ro/loopy/test=%s/settings/debug", tail);
    tree = sch_path_to_query (schema, NULL, path, SCH_F_MODIFY_DATA);
    CU_ASSERT (tree == NULL);
    CU_ASSERT (sch_last_err () == SCH_E_NOTWRITABLE);
    apteryx_free_tree (tree);
    g_free (path);

    /* Control: no reserved character */
    tree = sch_path_to_query (schema, NULL, "/logical-elements/logical-element-ro/loopy/test/settings/debug",
                              SCH_F_MODIFY_DATA);
    CU_ASSERT (tree == NULL);
    CU_ASSERT (sch_last_err () == SCH_E_NOTWRITABLE);
    apteryx_free_tree (tree);

    g_free (tail);
    sch_free (schema);
}

/* A list key given on the list node itself, followed by a path that does
 * not parse. The key node made for the list must be freed with the rest of
 * the partial tree. */
void
test_path_list_key_bad_child (void)
{
    sch_instance *schema = sch_load (TEST_SCHEMA_PATH);
    char *key = g_strnfill (RESERVED_KEY_TAIL_LEN, 'x');
    char *path;
    GNode *tree;

    CU_ASSERT (schema != NULL);
    if (!schema)
    {
        g_free (key);
        return;
    }

    /* Key on the list node, no flags */
    path = g_strdup_printf ("/test/settings/users=%s/nosuch", key);
    tree = sch_path_to_query (schema, NULL, path, 0);
    CU_ASSERT (tree == NULL);
    CU_ASSERT (sch_last_err () == SCH_E_NOSCHEMANODE);
    apteryx_free_tree (tree);
    g_free (path);

    /* Key predicate on the list node with SCH_F_XPATH */
    tree = sch_path_to_query (schema, NULL, "/test/settings/users[name='fred']/nosuch", SCH_F_XPATH);
    CU_ASSERT (tree == NULL);
    CU_ASSERT (sch_last_err () == SCH_E_NOSCHEMANODE);
    apteryx_free_tree (tree);

    /* Nested keyed lists: the failure is below the inner list */
    path = g_strdup_printf ("/test/animals/animal=%s/food=%s/nosuch", key, key);
    tree = sch_path_to_query (schema, NULL, path, 0);
    CU_ASSERT (tree == NULL);
    CU_ASSERT (sch_last_err () == SCH_E_NOSCHEMANODE);
    apteryx_free_tree (tree);
    g_free (path);

    /* Controls: the same paths with a valid child */
    path = g_strdup_printf ("/test/settings/users=%s/name", key);
    tree = sch_path_to_query (schema, NULL, path, 0);
    CU_ASSERT (tree != NULL);
    apteryx_free_tree (tree);
    g_free (path);
    tree = sch_path_to_query (schema, NULL, "/test/settings/users[name='fred']/name", SCH_F_XPATH);
    CU_ASSERT (tree_has_path (tree, "/settings/users/fred/name"));
    apteryx_free_tree (tree);

    g_free (key);
    sch_free (schema);
}

/* A query for a leaf that cannot be read returns no tree, and must free
 * the tree it parsed. */
void
test_path_query_write_only_leaf (void)
{
    sch_instance *schema = sch_load (TEST_SCHEMA_PATH);
    GNode *tree;

    CU_ASSERT (schema != NULL);
    if (!schema)
        return;

    tree = sch_path_to_query (schema, NULL, "/test/settings/writeonly", 0);
    CU_ASSERT (tree == NULL);
    apteryx_free_tree (tree);

    /* With a query string, which is split off before parsing */
    tree = sch_path_to_query (schema, NULL, "/test/settings/writeonly?depth=1", 0);
    CU_ASSERT (tree == NULL);
    apteryx_free_tree (tree);

    /* Controls: leaves that can be read */
    tree = sch_path_to_query (schema, NULL, "/test/settings/readonly", 0);
    CU_ASSERT (tree_has_path (tree, "/settings/readonly"));
    apteryx_free_tree (tree);
    tree = sch_path_to_query (schema, NULL, "/test/settings/priority", 0);
    CU_ASSERT (tree_has_path (tree, "/settings/priority"));
    apteryx_free_tree (tree);

    sch_free (schema);
}

CU_TestInfo tests_lua[] = {
    {"lua load module", test_lua_lib_load},
    {"lua load models", test_lua_api_load},
    {"lua api set get", test_lua_api_set_get},
    {"lua ns default set get", test_lua_ns_default_set_get},
    {"lua ns other set get", test_lua_ns_other_set_get},
    {"lua api list", test_lua_api_list},
    {"lua api trivial list", test_lua_api_trivial_list},
    {"lua api search", test_lua_api_search},
    {"lua load api memory usage", test_lua_load_api_memory},
    {"lua load api performance", test_lua_load_api_performance},
    {"lua api get performance", test_lua_api_perf_get},
    {"lua api set performance", test_lua_api_perf_set},
    {"schema names", test_schema_names},
    {"schema load modules", test_schema_load_modules},
    {"schema yang library", test_schema_yang_library},
    {"schema modules with features", test_schema_modules_with_features},
    {"schema yang library changes", test_schema_yang_library_changes},
    {"schema ref", test_schema_ref},
    {"yang library tool write", test_yang_library_tool_write},
    {"yang library tool module feature", test_yang_library_tool_module_feature},
    {"yang library tool every feature", test_yang_library_tool_every_feature},
    {"yang library tool exclude", test_yang_library_tool_exclude},
    {"yang library tool changes", test_yang_library_tool_changes},
    {"yang library tool print", test_yang_library_tool_print},
    {"yang library tool errors", test_yang_library_tool_errors},
    {"conditions if-feature", test_conditions_if_feature},
    {"json readonly nodes", test_json_readonly_nodes},
    {"json list keys", test_json_list_keys},
    {"pattern with alternatives", test_pattern_alternatives},
    {"conditions on empty data", test_conditions_empty_data},
    {"json keyless list", test_json_keyless_list},
    {"json empty lists", test_json_empty_lists},
    {"traverse empty lists", test_traverse_empty_lists},
    {"traverse replaced empty lists", test_traverse_replaced_empty_lists},
    {"schema operations", test_schema_operations},
    {"path key with reserved chars", test_path_key_with_reserved_chars},
    {"path reserved chars not writable", test_path_reserved_chars_not_writable},
    {"path list key bad child", test_path_list_key_bad_child},
    {"path query write only leaf", test_path_query_write_only_leaf},
    CU_TEST_INFO_NULL,
};

static CU_SuiteInfo suites[] = {
    {"LUA API", suite_init, suite_clean, NULL, NULL, tests_lua},
    CU_SUITE_INFO_NULL,
};

int
main (int argc, char *argv[])
{
    char *filter = NULL;
    int i = 0;

    /* Parse options */
    while ((i = getopt (argc, argv, "u::")) != -1)
    {
        switch (i)
        {
        case 'u':
            if (optarg && optarg[0] == '=')
            {
                memmove (optarg, optarg + 1, strlen (optarg));
            }
            filter = optarg;
            break;
        default:
            return 0;
        }
    }

    /* Initialize the CUnit test registry */
    if (CUE_SUCCESS != CU_initialize_registry ())
        return -1;
    assert (NULL != CU_get_registry ());
    assert (!CU_is_test_running ());

    /* Make some random numbers */
    srand (time (NULL));

    /* Need native library for tests */
    apteryx_init (false);

    /* Add tests */
    CU_SuiteInfo *suite = &suites[0];
    while (suite && suite->pName)
    {
        /* Default to running all tests of a suite */
        bool all = true;
        if (filter && strstr (suite->pName, filter) != NULL)
            all = true;
        else if (filter)
            all = false;
        CU_pSuite pSuite =
            CU_add_suite (suite->pName, suite->pInitFunc, suite->pCleanupFunc);
        if (pSuite == NULL)
        {
            fprintf (stderr, "suite registration failed - %s\n", CU_get_error_msg ());
            exit (EXIT_FAILURE);
        }
        CU_TestInfo *test = &suite->pTests[0];
        while (test && test->pName)
        {
            if (all || (filter && strstr (test->pName, filter) != NULL))
            {
                if (CU_add_test (pSuite, test->pName, test->pTestFunc) == NULL)
                {
                    fprintf (stderr, "test registration failed - %s\n",
                             CU_get_error_msg ());
                    exit (EXIT_FAILURE);
                }
            }
            test++;
        }
        suite++;
    }

    /* Run all tests using the CUnit Basic interface */
    CU_basic_set_mode (CU_BRM_VERBOSE);
    CU_set_error_action (CUEA_IGNORE);
    CU_basic_run_tests ();
    CU_cleanup_registry ();
    apteryx_shutdown ();
    return 0;
}
