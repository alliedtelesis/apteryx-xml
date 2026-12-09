/**
 * @file apteryx-yang-library.c
 * Write the YANG library (/yang-library, ietf-yang-library) of the models in
 * a path, with the features that are enabled: the servers (RESTCONF, NETCONF,
 * gNMI) load what it lists.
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
#include <stdio.h>
#include <stdbool.h>
#include <string.h>
#include <unistd.h>
#include <glib.h>
#include <apteryx.h>
#include "apteryx-xml.h"

#define DEFAULT_MODELS_PATH "/etc/apteryx/schema"

static void
usage (const char *name)
{
    printf ("Usage: %s [-h] [-n] [-m <path>] [-x <model>]... [<feature>]...\n"
            "Write the YANG library (" SCH_YANG_LIBRARY_PATH ") of the models in a path,\n"
            "with the features named enabled: \"name\" in every model that declares it,\n"
            "\"model:name\" only in that model. With no features named, every feature is.\n"
            "Only what changed is written, and nothing if nothing did. Prints the\n"
            "content-id.\n"
            "  -h   show this help\n"
            "  -n   print the YANG library, and do not write it\n"
            "  -m   the path of the models (default " DEFAULT_MODELS_PATH ")\n"
            "  -x   leave out a model\n", name);
}

static const char *
leaf (GNode *tree, const char *name)
{
    for (GNode *c = tree ? tree->children : NULL; c; c = c->next)
    {
        if (g_strcmp0 (APTERYX_NAME (c), name) == 0)
            return APTERYX_HAS_VALUE (c) ? APTERYX_VALUE (c) : NULL;
    }
    return NULL;
}

int
main (int argc, char **argv)
{
    const char *path = DEFAULT_MODELS_PATH;
    GPtrArray *excluded = g_ptr_array_new ();
    bool print = false;
    sch_instance *all;
    sch_instance *schema;
    GHashTable *modules;
    GNode *library;
    int ret = 1;
    int c;

    while ((c = getopt (argc, argv, "hnm:x:")) != -1)
    {
        switch (c)
        {
        case 'n':
            print = true;
            break;
        case 'm':
            path = optarg;
            break;
        case 'x':
            g_ptr_array_add (excluded, optarg);
            break;
        case 'h':
            usage (argv[0]);
            g_ptr_array_free (excluded, true);
            return 0;
        default:
            usage (argv[0]);
            g_ptr_array_free (excluded, true);
            return 1;
        }
    }

    /* Every model with every feature, to choose from. No models (as when the
       path is wrong) is an error, and not a YANG library with none */
    all = g_file_test (path, G_FILE_TEST_IS_DIR) ? sch_load (path) : NULL;
    if (!all || !sch_get_loaded_models (all))
    {
        fprintf (stderr, "No models in %s\n", path);
        sch_free (all);
        g_ptr_array_free (excluded, true);
        return 1;
    }
    modules = sch_modules_with_features (all, optind < argc ?
                                         (const char *const *) &argv[optind] : NULL);
    sch_free (all);
    for (guint i = 0; i < excluded->len; i++)
        g_hash_table_remove (modules, excluded->pdata[i]);
    g_ptr_array_free (excluded, true);

    /* Loaded as the servers load them, so that a model with nothing left is
       left out */
    schema = sch_load_modules (path, modules);
    g_hash_table_destroy (modules);
    if (!schema)
    {
        fprintf (stderr, "Cannot load the models in %s\n", path);
        return 1;
    }
    library = sch_yang_library_create (schema);
    sch_free (schema);

    if (print)
    {
        apteryx_print_tree (library, stdout);
        ret = 0;
    }
    else if (apteryx_init (false))
    {
        GNode *current = apteryx_get_tree (SCH_YANG_LIBRARY_PATH);
        GNode *changes = sch_yang_library_changes (current, library);

        ret = 0;
        if (changes && !apteryx_set_tree (changes))
        {
            fprintf (stderr, "Cannot write %s\n", SCH_YANG_LIBRARY_PATH);
            ret = 1;
        }
        if (ret == 0)
            printf ("%s\n", leaf (library, "content-id"));
        apteryx_free_tree (changes);
        apteryx_free_tree (current);
        apteryx_shutdown ();
    }
    else
    {
        fprintf (stderr, "Cannot connect to Apteryx\n");
    }
    apteryx_free_tree (library);
    return ret;
}
