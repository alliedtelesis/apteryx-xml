/**
 * @file sch_yang_library.c
 * The YANG library (ietf-yang-library, RFC 8525) of a schema: the tree that
 * lists the modules it has loaded, and the modules and features a tree lists.
 *
 * Copyright 2026, Allied Telesis Labs New Zealand, Ltd
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library. If not, see <http://www.gnu.org/licenses/>
 */
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <glib.h>
#include <apteryx.h>
#include "apteryx-xml.h"

#define MODULE_SET "common"
#define DATASTORE "ietf-datastores:running"

static GNode *
add_leaf (GNode *parent, const char *name, const char *value)
{
    return APTERYX_LEAF (parent, g_strdup (name), g_strdup (value));
}

static int
compare_strings (gconstpointer a, gconstpointer b)
{
    return strcmp (*(char *const *) a, *(char *const *) b);
}

/* A comma-separated list, sorted, without empty items */
static gchar **
sorted_list (const char *list)
{
    gchar **items = g_strsplit (list ? list : "", ",", -1);
    int n = 0;

    for (int i = 0; items[i]; i++)
    {
        if (items[i][0])
            items[n++] = items[i];
        else
            g_free (items[i]);
    }
    items[n] = NULL;
    qsort (items, n, sizeof (gchar *), compare_strings);
    return items;
}

/* A content-id that is the same for the same modules: the FNV-1a hash of a
 * line for each module ("name revision namespace features deviations", lists
 * sorted and comma-separated), sorted, each ending in a newline */
static gchar *
content_id (GPtrArray *lines)
{
    uint32_t hash = 2166136261u;

    g_ptr_array_sort (lines, compare_strings);
    for (guint i = 0; i < lines->len; i++)
    {
        for (const unsigned char *c = lines->pdata[i]; *c; c++)
            hash = (hash ^ *c) * 16777619u;
        hash = (hash ^ '\n') * 16777619u;
    }
    return g_strdup_printf ("%08x", hash);
}

/**
 * The YANG library of the modules a schema has loaded, as a tree to write
 * at SCH_YANG_LIBRARY_PATH: the module set "common" with each module, its
 * revision, namespace, features and deviations; the schema and datastore
 * that use it; and a content-id that is the same for the same modules.
 * Free it with apteryx_free_tree.
 */
GNode *
sch_yang_library_create (sch_instance *instance)
{
    GNode *root = APTERYX_NODE (NULL, g_strdup (SCH_YANG_LIBRARY_PATH));
    GNode *set = APTERYX_NODE (APTERYX_NODE (root, g_strdup ("module-set")), g_strdup (MODULE_SET));
    GNode *modules = APTERYX_NODE (set, g_strdup ("module"));
    GNode *node;
    GPtrArray *lines = g_ptr_array_new_with_free_func (g_free);
    gchar *id;

    add_leaf (set, "name", MODULE_SET);
    for (GList *iter = sch_get_loaded_models (instance); iter; iter = iter->next)
    {
        sch_loaded_model *loaded = iter->data;
        gchar **features;
        gchar **deviations;
        gchar *f;
        gchar *d;

        if (!loaded->model || !loaded->model[0])
            continue;
        node = APTERYX_NODE (modules, g_strdup (loaded->model));
        add_leaf (node, "name", loaded->model);
        if (loaded->version)
            add_leaf (node, "revision", loaded->version);
        if (loaded->ns_href)
            add_leaf (node, "namespace", loaded->ns_href);
        features = sorted_list (loaded->features);
        if (features[0])
        {
            GNode *list = APTERYX_NODE (node, g_strdup ("feature"));
            for (int i = 0; features[i]; i++)
                add_leaf (list, features[i], features[i]);
        }
        deviations = sorted_list (loaded->deviations);
        if (deviations[0])
        {
            GNode *list = APTERYX_NODE (node, g_strdup ("deviation"));
            for (int i = 0; deviations[i]; i++)
                add_leaf (list, deviations[i], deviations[i]);
        }
        f = g_strjoinv (",", features);
        d = g_strjoinv (",", deviations);
        g_ptr_array_add (lines, g_strdup_printf ("%s %s %s %s %s", loaded->model,
                                                 loaded->version ? : "",
                                                 loaded->ns_href ? : "", f, d));
        g_free (f);
        g_free (d);
        g_strfreev (features);
        g_strfreev (deviations);
    }

    node = APTERYX_NODE (APTERYX_NODE (root, g_strdup ("schema")), g_strdup (MODULE_SET));
    add_leaf (node, "name", MODULE_SET);
    add_leaf (APTERYX_NODE (node, g_strdup ("module-set")), MODULE_SET, MODULE_SET);
    node = APTERYX_NODE (APTERYX_NODE (root, g_strdup ("datastore")), g_strdup (DATASTORE));
    add_leaf (node, "name", DATASTORE);
    add_leaf (node, "schema", MODULE_SET);

    id = content_id (lines);
    add_leaf (root, "content-id", id);
    g_free (id);
    g_ptr_array_free (lines, TRUE);
    return root;
}

static GNode *
child (GNode *node, const char *name)
{
    for (GNode *c = node ? node->children : NULL; c; c = c->next)
    {
        if (g_strcmp0 (APTERYX_NAME (c), name) == 0)
            return c;
    }
    return NULL;
}

/**
 * The modules a YANG library lists, with the features each enables, as
 * sch_load_modules takes them: model name -> a set (GHashTable) of feature
 * names. library is the tree at SCH_YANG_LIBRARY_PATH, as apteryx_get_tree
 * returns it; the modules of every module set are included. NULL if it
 * lists no modules. Free it with g_hash_table_destroy.
 */
GHashTable *
sch_yang_library_modules (GNode *library)
{
    GHashTable *modules = g_hash_table_new_full (g_str_hash, g_str_equal, g_free,
                                                 (GDestroyNotify) g_hash_table_destroy);

    for (GNode *set = child (library, "module-set") ? child (library, "module-set")->children : NULL;
         set; set = set->next)
    {
        for (GNode *m = child (set, "module") ? child (set, "module")->children : NULL; m; m = m->next)
        {
            GHashTable *features = g_hash_table_lookup (modules, APTERYX_NAME (m));

            if (!features)
            {
                features = g_hash_table_new_full (g_str_hash, g_str_equal, g_free, NULL);
                g_hash_table_insert (modules, g_strdup (APTERYX_NAME (m)), features);
            }
            for (GNode *f = child (m, "feature") ? child (m, "feature")->children : NULL; f; f = f->next)
                g_hash_table_add (features, g_strdup (APTERYX_NAME (f)));
        }
    }
    if (g_hash_table_size (modules) == 0)
    {
        g_hash_table_destroy (modules);
        return NULL;
    }
    return modules;
}

/* Whether a feature is in a list of feature names, as "name" (in every
 * module) or "module:name" */
static bool
feature_listed (const char *const *features, const char *module, const char *name)
{
    size_t len = strlen (module);

    for (int i = 0; features[i]; i++)
    {
        const char *f = features[i];

        if (strcmp (f, name) == 0 ||
            (strncmp (f, module, len) == 0 && f[len] == ':' && strcmp (f + len + 1, name) == 0))
            return true;
    }
    return false;
}

/**
 * The modules a schema has loaded, each with the features of it (those it
 * declares) that a list names, as sch_load_modules takes them: a name
 * ("ntp") enables the feature of that name in every module that declares
 * one, and "module:name" only in that module. With no list (features NULL)
 * every feature a module declares is enabled. Load the schema with every
 * feature (sch_load) to have every feature to choose from. Free the table
 * with g_hash_table_destroy.
 */
GHashTable *
sch_modules_with_features (sch_instance *instance, const char *const *features)
{
    GHashTable *modules = g_hash_table_new_full (g_str_hash, g_str_equal, g_free,
                                                 (GDestroyNotify) g_hash_table_destroy);

    for (GList *iter = sch_get_loaded_models (instance); iter; iter = iter->next)
    {
        sch_loaded_model *loaded = iter->data;
        GHashTable *enabled;
        gchar **declared;

        if (!loaded->model || !loaded->model[0])
            continue;
        enabled = g_hash_table_lookup (modules, loaded->model);
        if (!enabled)
        {
            enabled = g_hash_table_new_full (g_str_hash, g_str_equal, g_free, NULL);
            g_hash_table_insert (modules, g_strdup (loaded->model), enabled);
        }
        declared = sorted_list (loaded->features);
        for (int i = 0; declared[i]; i++)
        {
            if (!features || feature_listed (features, loaded->model, declared[i]))
                g_hash_table_add (enabled, g_strdup (declared[i]));
        }
        g_strfreev (declared);
    }
    return modules;
}

/* Add to out the removal of every leaf under node (as empty values) */
static void
add_removals (GNode *out, GNode *node)
{
    if (APTERYX_HAS_VALUE (node))
    {
        add_leaf (out, APTERYX_NAME (node), "");
        return;
    }
    out = APTERYX_NODE (out, g_strdup (APTERYX_NAME (node)));
    for (GNode *c = node->children; c; c = c->next)
        add_removals (out, c);
}

/* Add to out what changes the children of old into those of new */
static void
add_changes (GNode *out, GNode *old, GNode *new)
{
    for (GNode *n = new ? new->children : NULL; n; n = n->next)
    {
        GNode *o = child (old, APTERYX_NAME (n));

        if (APTERYX_HAS_VALUE (n))
        {
            if (!o || !APTERYX_HAS_VALUE (o) || g_strcmp0 (APTERYX_VALUE (o), APTERYX_VALUE (n)) != 0)
                add_leaf (out, APTERYX_NAME (n), APTERYX_VALUE (n));
        }
        else
        {
            GNode *sub = APTERYX_NODE (out, g_strdup (APTERYX_NAME (n)));

            if (o && APTERYX_HAS_VALUE (o))
            {
                add_leaf (out, APTERYX_NAME (o), "");
                o = NULL;
            }
            add_changes (sub, o, n);
            if (!sub->children)
                apteryx_free_tree (sub);
        }
    }
    for (GNode *o = old ? old->children : NULL; o; o = o->next)
    {
        if (!child (new, APTERYX_NAME (o)))
            add_removals (out, o);
    }
}

/**
 * What to write to change one YANG library into another: the values that
 * are new or different, and empty values for those removed, as a tree to
 * write at SCH_YANG_LIBRARY_PATH (with apteryx_set_tree), or NULL if they
 * are the same. current is the YANG library there is (as apteryx_get_tree
 * returns it, or NULL for none), and library the one wanted (as
 * sch_yang_library_create makes it). Free it with apteryx_free_tree.
 */
GNode *
sch_yang_library_changes (GNode *current, GNode *library)
{
    GNode *changes = APTERYX_NODE (NULL, g_strdup (SCH_YANG_LIBRARY_PATH));

    add_changes (changes, current, library);
    if (!changes->children)
    {
        apteryx_free_tree (changes);
        return NULL;
    }
    return changes;
}
