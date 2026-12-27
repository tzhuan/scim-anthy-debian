/* -*- Mode: C++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */
/*
 *  Copyright (C) 2004 Hiroyuki Ikezoe
 *  Copyright (C) 2004-2005 Takuro Ashie
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; either version 2, or (at your option)
 *  any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program; if not, write to the Free Software
 *  Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301 USA.
 */

/*
 * Based on scim-hangul.
 * Copyright (c) 2004 James Su <suzhe@turbolinux.com.cn>
 */

#ifdef HAVE_CONFIG_H
  #include <config.h>
#endif

#include <string.h>
#include <gtk/gtk.h>
#include <gdk/gdkkeysyms.h>

#define Uses_SCIM_CONFIG_BASE
#define Uses_SCIM_EVENT
#define SCIM_ANTHY_USE_GTK
#include <scim.h>
#include <gtk/scimkeyselection.h>
#include "scim_anthy_intl.h"
#include "scim_anthy_style_file.h"
#include "scim_anthy_prefs.h"
#include "scim_anthy_default_tables.h"
#include "scim_anthy_setup.h"
#include "scim_anthy_setup_romaji.h"
#include "scim_anthy_setup_kana.h"
#include "scim_anthy_utils.h"
#include "scim_anthy_color_button.h"

using namespace scim;
using namespace scim_anthy;

#define scim_module_init anthy_imengine_setup_LTX_scim_module_init
#define scim_module_exit anthy_imengine_setup_LTX_scim_module_exit

#define scim_setup_module_create_ui       anthy_imengine_setup_LTX_scim_setup_module_create_ui
#define scim_setup_module_get_category    anthy_imengine_setup_LTX_scim_setup_module_get_category
#define scim_setup_module_get_name        anthy_imengine_setup_LTX_scim_setup_module_get_name
#define scim_setup_module_get_description anthy_imengine_setup_LTX_scim_setup_module_get_description
#define scim_setup_module_load_config     anthy_imengine_setup_LTX_scim_setup_module_load_config
#define scim_setup_module_save_config     anthy_imengine_setup_LTX_scim_setup_module_save_config
#define scim_setup_module_query_changed   anthy_imengine_setup_LTX_scim_setup_module_query_changed

#define DATA_POINTER_KEY "scim-anthy::ConfigPointer"
#define INDEX_KEY        "scim-anthy::Index"

namespace scim_anthy {

static GtkWidget * create_setup_window (void);
static void        load_style_files    (const char *dirname);
static void        load_config         (const ConfigPointer &config);
static void        save_config         (const ConfigPointer &config);
static bool        query_changed       (void);

//static StyleFiles __style_list;
//static StyleFile  __user_style_file;
StyleFiles __style_list;
StyleFile  __user_style_file;
// Under scim's user data directory, like the engine's user diction.
static String
user_config_dir_name (void)
{
    return scim_get_user_data_dir () + String (SCIM_PATH_DELIM_STRING "Anthy");
}

static String
user_style_dir_name (void)
{
    return user_config_dir_name () + String (SCIM_PATH_DELIM_STRING "style");
}

static String
user_style_file_name (void)
{
    return user_config_dir_name () + String (SCIM_PATH_DELIM_STRING "config.sty");
}

}

// Module Interface.
extern "C" {
    void scim_module_init (void)
    {
        bindtextdomain (GETTEXT_PACKAGE, SCIM_ANTHY_LOCALEDIR);
        bind_textdomain_codeset (GETTEXT_PACKAGE, "UTF-8");
    }

    void scim_module_exit (void)
    {
    }

    GtkWidget * scim_setup_module_create_ui (void)
    {
        return create_setup_window ();
    }

    String scim_setup_module_get_category (void)
    {
        return String ("IMEngine");
    }

    String scim_setup_module_get_name (void)
    {
        return String (_("Anthy"));
    }

    String scim_setup_module_get_description (void)
    {
        return String (_("An Anthy IMEngine Module."));
    }

    void scim_setup_module_load_config (const ConfigPointer &config)
    {
        load_config (config);
    }

    void scim_setup_module_save_config (const ConfigPointer &config)
    {
        save_config (config);
    }

    bool scim_setup_module_query_changed ()
    {
        return query_changed ();
    }
} // extern "C"



namespace scim_anthy {

// Internal data structure
struct KeyboardConfigPage
{
    const char       *label;
    StringConfigData *data;
};

struct ComboConfigCandidate
{
    const char *label;
    const char *data;
};

enum {
    COLUMN_LABEL = 0,
    COLUMN_VALUE = 1,
    COLUMN_DESC  = 2,
    COLUMN_DATA  = 3,
    N_COLUMNS    = 4,
};

// Internal data declaration.
bool __config_changed = false;
bool __style_changed  = false;
static GtkWidget   * __widget_key_categories_menu   = NULL;
static GtkWidget   * __widget_key_filter            = NULL;
static GtkWidget   * __widget_key_filter_button     = NULL;
static GtkWidget   * __widget_key_theme_menu        = NULL;
static GtkWidget   * __widget_key_list_view         = NULL;
static GtkWidget   * __widget_choose_keys_button    = NULL;

static String __config_key_theme      = SCIM_ANTHY_CONFIG_KEY_THEME_DEFAULT;
static String __config_key_theme_file = SCIM_ANTHY_CONFIG_KEY_THEME_FILE_DEFAULT;

static struct KeyboardConfigPage __key_conf_pages[] =
{
    {N_("Mode keys"),          config_keyboards_mode},
    {N_("Edit keys"),          config_keyboards_edit},
    {N_("Caret keys"),         config_keyboards_caret},
    {N_("Segments keys"),      config_keyboards_segments},
    {N_("Candidates keys"),    config_keyboards_candidates},
    {N_("Direct select keys"), config_keyboards_direct_select},
    {N_("Convert keys"),       config_keyboards_converting},
    {N_("Dictionary keys"),    config_keyboards_dict},
};
static unsigned int __key_conf_pages_num = sizeof (__key_conf_pages) / sizeof (KeyboardConfigPage);

const int KEY_CATEGORY_INDEX_OFFSET        = 1;
const int KEY_CATEGORY_INDEX_ALL           = 0;
const int KEY_CATEGORY_INDEX_SEARCH_BY_KEY = __key_conf_pages_num + 1;

const int KEY_THEME_INDEX_USER_DEFINED = 0;
const int KEY_THEME_INDEX_DEFAULT      = 1;

static ComboConfigCandidate input_modes[] =
{
    {N_("Hiragana"),            "Hiragana"},
    {N_("Katakana"),            "Katakana"},
    {N_("Half width katakana"), "HalfKatakana"},
    {N_("Latin"),               "Latin"},
    {N_("Wide latin"),          "WideLatin"},
    {NULL, NULL},
};

static ComboConfigCandidate typing_methods[] =
{
    {N_("Romaji typing method"),      "Romaji"},
    {N_("Kana typing method"),        "Kana"},
    {N_("Thumb shift typing method"), "NICOLA"},
    {NULL, NULL},
};

static ComboConfigCandidate conversion_modes[] =
{
    {N_("Multi segment"),                        "MultiSeg"},
    {N_("Single segment"),                       "SingleSeg"},
    {N_("Convert as you type (Multi segment)"),  "CAYT_MultiSeg"},
    {N_("Convert as you type (Single segment)"), "CAYT_SingleSeg"},
    {NULL, NULL},
};

static ComboConfigCandidate period_styles[] =
{
    {"\xE3\x80\x81\xE3\x80\x82", "Japanese"},
    {"\xEF\xBC\x8C\xE3\x80\x82", "WideLatin_Japanese"},
    {"\xEF\xBC\x8C\xEF\xBC\x8E", "WideLatin"},
    {",.",                       "Latin"},
    {NULL, NULL},
};

static ComboConfigCandidate symbol_styles[] =
{
    {"\xE3\x80\x8C\xE3\x80\x8D\xE3\x83\xBB", "Japanese"},
    {"\xE3\x80\x8C\xE3\x80\x8D\xEF\xBC\x8F", "CornerBracket_WideSlash"},
    {"\xEF\xBC\xBB\xEF\xBC\xBD\xE3\x83\xBB", "WideBracket_MiddleDot"},
    {"\xEF\xBC\xBB\xEF\xBC\xBD\xEF\xBC\x8F", "WideBracket_WideSlash"},
    {NULL, NULL},
};

static ComboConfigCandidate space_types[] =
{
    {N_("Follow input mode"), "FollowMode"},
    {N_("Wide"),              "Wide"},
    {N_("Half"),              "Half"},
    {NULL, NULL},
};

static ComboConfigCandidate ten_key_types[] =
{
    {N_("Follow input mode"), "FollowMode"},
    {N_("Wide"),              "Wide"},
    {N_("Half"),              "Half"},
    {NULL, NULL},
};

static ComboConfigCandidate behavior_on_period[] =
{
    {N_("Do nothing"),       "None"},
    {N_("Start conversion"), "Convert"},
    {N_("Commit"),           "Commit"},
    {NULL, NULL},
};

#if 0
static ComboConfigCandidate behavior_on_focus_out[] =
{
    {N_("Commit"), "Commit"},
    {N_("Clear"),  "Clear"},
    {NULL, NULL},
};
#endif

static ComboConfigCandidate dict_encoding[] =
{
    {N_("UTF-8"),     "UTF-8"},
    {N_("EUC-JP"),    "EUC-JP"},
    {N_("EUC-JP-MS"), "EUC-JP-MS"},
    {NULL, NULL},
};

static ComboConfigCandidate preedit_style[] =
{
    {N_("No decoration"), "None"},
    {N_("Underline"),     "Underline"},
    {N_("Reverse"),       "Reverse"},
    {N_("Highlight"),     "Highlight"},
    {N_("String color"),  "FGColor"},
    {N_("BG color"),      "BGColor"},
    {N_("Both color"),    "Color"},
    {NULL, NULL},
};


static void     setup_key_theme_menu              (GtkWidget *omenu);
static void     setup_widget_value                (void);

static void     on_default_editable_changed       (GtkEditable      *editable,
                                                   gpointer          user_data);
static void     on_default_toggle_button_toggled  (GtkCheckButton   *togglebutton,
                                                   gpointer          user_data);
static void     on_default_spin_button_changed    (GtkSpinButton    *spinbutton,
                                                   gpointer          user_data);
static void     on_default_key_selection_clicked  (GtkButton        *button,
                                                   gpointer          user_data);
static void     on_default_combo_changed          (GtkEditable      *editable,
                                                   gpointer          user_data);
static void     on_default_option_menu_changed    (GtkWidget    *omenu,
                                                   gpointer          user_data);
static void     on_preedit_style_menu_changed     (GtkWidget    *omenu,
                                                   gpointer          user_data);
static void     on_key_filter_selection_clicked   (GtkButton        *button,
                                                   gpointer          user_data);
static void     on_dict_menu_label_toggled        (GtkCheckButton   *togglebutton,
                                                   gpointer          user_data);
static void     on_key_category_menu_changed      (GtkWidget    *omenu,
                                                   gpointer          user_data);
static void     on_key_list_view_row_activated    (GtkTreeView       *treeview,
                                                   GtkTreePath       *path,
                                                   GtkTreeViewColumn *column,
                                                   gpointer           user_data);
static void     on_key_theme_menu_changed         (GtkWidget    *omenu,
                                                   gpointer          user_data);
static void     on_key_list_selection_changed     (GtkTreeSelection *selection,
                                                   gpointer          data);
static void     on_choose_keys_button_clicked     (GtkWidget        *button,
                                                   gpointer          data);
static void     on_dict_launch_button_clicked     (GtkButton        *button,
                                                   gpointer          user_data);
static void     on_use_custom_lookup_window_toggled
                                                  (GtkCheckButton   *button,
                                                   gpointer          user_data);
static void     on_color_button_changed           (ScimAnthyColorButton *button,
                                                   gpointer              user_data);


static StringConfigData *
find_key_config_entry (const char *config_key)
{
    for (unsigned int j = 0; j < __key_conf_pages_num; j++) {
        for (unsigned int i = 0; __key_conf_pages[j].data[i].key; i++) {
            StringConfigData *entry = &__key_conf_pages[j].data[i];
            if (entry->key && !strcmp (entry->key, config_key))
                return entry;
        }
    }

    return NULL;
}

GtkWidget *
create_subgroup_label (const char *text, GtkWidget *table, gint idx)
{
    GtkWidget *hbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_widget_set_margin_start (hbox, 4);
    gtk_widget_set_margin_end (hbox, 4);
    gtk_widget_set_margin_top (hbox, 4);
    gtk_widget_set_margin_bottom (hbox, 4);
    gtk_grid_attach (GTK_GRID (table), hbox, 0, idx, 4, 1);
    gtk_widget_set_margin_start (hbox, 4);
    gtk_widget_set_margin_end (hbox, 4);
    gtk_widget_set_margin_top (hbox, 4);
    gtk_widget_set_margin_bottom (hbox, 4);

    GtkWidget *label = gtk_label_new (text);
    gtk_label_set_use_markup (GTK_LABEL (label), TRUE);
    gtk_box_append (GTK_BOX (hbox), label);

    return hbox;
}

/* all check buttons will be migrated to this function */
GtkWidget *
create_check_button (const char *config_key, GtkWidget *table, int idx)
{
    BoolConfigData *entry = find_bool_config_entry (config_key);
    if (!entry)
        return NULL;

    GtkWidget *alignment = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_grid_attach (GTK_GRID (table), alignment, 0, idx, 4, 1);
    gtk_widget_set_margin_start (alignment, 4);
    gtk_widget_set_margin_end (alignment, 4);
    gtk_widget_set_margin_top (alignment, 4);
    gtk_widget_set_margin_bottom (alignment, 4);

    entry->widget = gtk_check_button_new_with_mnemonic (_(entry->label));
    gtk_widget_set_margin_start (GTK_WIDGET (entry->widget), 4);
    gtk_widget_set_margin_end (GTK_WIDGET (entry->widget), 4);
    gtk_widget_set_margin_top (GTK_WIDGET (entry->widget), 4);
    gtk_widget_set_margin_bottom (GTK_WIDGET (entry->widget), 4);
    g_signal_connect (G_OBJECT (entry->widget), "toggled",
                      G_CALLBACK (on_default_toggle_button_toggled),
                      entry);
    gtk_box_append (GTK_BOX (alignment), GTK_WIDGET (entry->widget));

    g_object_set_data (G_OBJECT (entry->widget), "alignment-widget",
                       (gpointer) alignment);

    if (entry->tooltip)
        gtk_widget_set_tooltip_text (GTK_WIDGET (entry->widget), _(entry->tooltip));

    return GTK_WIDGET (entry->widget);
}

GtkWidget *
create_spin_button (const char *config_key, GtkWidget *table, int idx)
{
    IntConfigData *entry = find_int_config_entry (config_key);
    if (!entry)
        return NULL;

    GtkWidget *alignment = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_grid_attach (GTK_GRID (table), alignment, 0, idx, 1, 1);
    gtk_widget_set_margin_start (alignment, 4);
    gtk_widget_set_margin_end (alignment, 4);
    gtk_widget_set_margin_top (alignment, 4);
    gtk_widget_set_margin_bottom (alignment, 4);

    GtkWidget *label = gtk_label_new_with_mnemonic (_(entry->label));
    gtk_label_set_xalign (GTK_LABEL (label), 0.0);
    gtk_label_set_yalign (GTK_LABEL (label), 0.5);
    gtk_widget_set_margin_start (label, 4);
    gtk_widget_set_margin_end (label, 4);
    gtk_box_append (GTK_BOX (alignment), label);

    GtkWidget *hbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_grid_attach (GTK_GRID (table), GTK_WIDGET (hbox), 1, idx, 1, 1);
    gtk_widget_set_margin_start (GTK_WIDGET (hbox), 4);
    gtk_widget_set_margin_end (GTK_WIDGET (hbox), 4);
    gtk_widget_set_margin_top (GTK_WIDGET (hbox), 4);
    gtk_widget_set_margin_bottom (GTK_WIDGET (hbox), 4);

    entry->widget = gtk_spin_button_new_with_range (entry->min, entry->max,
                                                    entry->step);
    gtk_label_set_mnemonic_widget (GTK_LABEL (label),
                                   GTK_WIDGET (entry->widget));
    gtk_box_append (GTK_BOX (hbox), GTK_WIDGET (entry->widget));
    g_signal_connect (G_OBJECT (entry->widget), "value-changed",
                      G_CALLBACK (on_default_spin_button_changed),
                      entry);

    g_object_set_data (G_OBJECT (entry->widget), "alignment-widget",
                       (gpointer) alignment);
    g_object_set_data (G_OBJECT (entry->widget), "label-widget",
                       (gpointer) label);

    if (entry->unit) {
        label = gtk_label_new_with_mnemonic (_(entry->unit));
        gtk_label_set_xalign (GTK_LABEL (label), 0.0);
        gtk_label_set_yalign (GTK_LABEL (label), 0.5);
        gtk_widget_set_margin_start (label, 4);
        gtk_widget_set_margin_end (label, 4);
        gtk_box_append (GTK_BOX (hbox), GTK_WIDGET (label));
    }

    if (entry->tooltip)
        gtk_widget_set_tooltip_text (GTK_WIDGET (entry->widget), _(entry->tooltip));

    return GTK_WIDGET (entry->widget);
}

GtkWidget *
create_entry (const char *config_key, GtkWidget *table, int idx)
{
    StringConfigData *entry = find_string_config_entry (config_key);
    if (!entry)
        return NULL;

    GtkWidget *alignment = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_grid_attach (GTK_GRID (table), alignment, 0, idx, 1, 1);
    gtk_widget_set_margin_start (alignment, 4);
    gtk_widget_set_margin_end (alignment, 4);
    gtk_widget_set_margin_top (alignment, 4);
    gtk_widget_set_margin_bottom (alignment, 4);

    GtkWidget *label = gtk_label_new (NULL);
    gtk_label_set_text_with_mnemonic (GTK_LABEL (label), _(entry->label));
    gtk_label_set_xalign (GTK_LABEL (label), 0.0);
    gtk_label_set_yalign (GTK_LABEL (label), 0.5);
    gtk_widget_set_margin_start (label, 4);
    gtk_widget_set_margin_end (label, 4);
    gtk_box_append (GTK_BOX (alignment), label);
    (entry)->widget = gtk_entry_new ();
    gtk_label_set_mnemonic_widget (GTK_LABEL (label),
                                   GTK_WIDGET (entry->widget));
    g_signal_connect ((gpointer) (entry)->widget, "changed",
                      G_CALLBACK (on_default_editable_changed),
                      entry);
    gtk_grid_attach (GTK_GRID (table), GTK_WIDGET (entry->widget), 1, idx, 1, 1);
    gtk_widget_set_hexpand (GTK_WIDGET (entry->widget), TRUE);
    gtk_widget_set_margin_start (GTK_WIDGET (entry->widget), 4);
    gtk_widget_set_margin_end (GTK_WIDGET (entry->widget), 4);
    gtk_widget_set_margin_top (GTK_WIDGET (entry->widget), 4);
    gtk_widget_set_margin_bottom (GTK_WIDGET (entry->widget), 4);

    g_object_set_data (G_OBJECT (entry->widget), "alignment-widget",
                       (gpointer) alignment);
    g_object_set_data (G_OBJECT (entry->widget), "label-widget",
                       (gpointer) label);

    if (entry->tooltip)
        gtk_widget_set_tooltip_text (GTK_WIDGET (entry->widget), _(entry->tooltip));

    return GTK_WIDGET (entry->widget);
}

void
set_left_padding (GtkWidget *widget, gint padding)
{
    GtkWidget *alignment = GTK_WIDGET(g_object_get_data (G_OBJECT (widget),
                                                     "alignment-widget"));
    g_return_if_fail (alignment);
    /* the 4px matches the grid spacing the widget was attached with */
    gtk_widget_set_margin_start (alignment, 4 + padding);
}

void
theme_menu_append (GtkWidget *combo, gint idx, const char *label)
{
    gchar id[16];
    g_snprintf (id, sizeof (id), "%d", idx);
    gtk_combo_box_text_append (GTK_COMBO_BOX_TEXT (combo), id, label);
}

void
theme_menu_set_active (GtkWidget *combo, gint idx)
{
    gchar id[16];
    g_snprintf (id, sizeof (id), "%d", idx);
    gtk_combo_box_set_active_id (GTK_COMBO_BOX (combo), id);
}

gint
theme_menu_get_active (GtkWidget *combo)
{
    const gchar *id = gtk_combo_box_get_active_id (GTK_COMBO_BOX (combo));
    return id ? (gint) g_ascii_strtoll (id, NULL, 10) : -1;
}

GtkWidget *
create_combo (const char *config_key, gpointer candidates_p,
              GtkWidget *table, gint idx)
{
    StringConfigData *entry = find_string_config_entry (config_key);
    if (!entry)
        return NULL;

    GtkWidget *alignment = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_grid_attach (GTK_GRID (table), alignment, 0, idx, 1, 1);
    gtk_widget_set_margin_start (alignment, 4);
    gtk_widget_set_margin_end (alignment, 4);
    gtk_widget_set_margin_top (alignment, 4);
    gtk_widget_set_margin_bottom (alignment, 4);

    GtkWidget *label;
    label = gtk_label_new_with_mnemonic (_(entry->label));
    gtk_label_set_xalign (GTK_LABEL (label), 0.0);
    gtk_label_set_yalign (GTK_LABEL (label), 0.5);
    gtk_widget_set_margin_start (label, 4);
    gtk_widget_set_margin_end (label, 4);
    gtk_box_append (GTK_BOX (alignment), label);

    entry->widget = gtk_combo_box_text_new_with_entry ();
    GtkWidget *combo_box_entry = gtk_combo_box_get_child (GTK_COMBO_BOX (entry->widget));
    gtk_label_set_mnemonic_widget (GTK_LABEL (label), combo_box_entry);
    gtk_editable_set_editable (GTK_EDITABLE (combo_box_entry), FALSE);

    gtk_grid_attach (GTK_GRID (table), GTK_WIDGET (entry->widget), 1, idx, 1, 1);
    gtk_widget_set_hexpand (GTK_WIDGET (entry->widget), TRUE);
    gtk_widget_set_margin_start (GTK_WIDGET (entry->widget), 4);
    gtk_widget_set_margin_end (GTK_WIDGET (entry->widget), 4);
    gtk_widget_set_margin_top (GTK_WIDGET (entry->widget), 4);
    gtk_widget_set_margin_bottom (GTK_WIDGET (entry->widget), 4);
    g_object_set_data (G_OBJECT (combo_box_entry),
                       DATA_POINTER_KEY,
                       (gpointer) candidates_p);

    g_signal_connect (G_OBJECT (combo_box_entry), "changed",
                      G_CALLBACK (on_default_combo_changed),
                      entry);

    g_object_set_data (G_OBJECT (entry->widget), "alignment-widget",
                       (gpointer) alignment);
    g_object_set_data (G_OBJECT (entry->widget), "label-widget",
                       (gpointer) label);

    if (entry->tooltip)
        gtk_widget_set_tooltip_text (
            gtk_combo_box_get_child (GTK_COMBO_BOX (entry->widget)), _(entry->tooltip));

    return GTK_WIDGET (entry->widget);
}

GtkWidget *
create_option_menu (const char *config_key, gpointer candidates_p,
                    GtkWidget *table, gint idx)
{
    StringConfigData *entry = find_string_config_entry (config_key);
    ComboConfigCandidate *data = static_cast<ComboConfigCandidate*> (candidates_p);
    if (!entry)
        return NULL;

    GtkWidget *alignment = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_grid_attach (GTK_GRID (table), alignment, 0, idx, 1, 1);
    gtk_widget_set_margin_start (alignment, 4);
    gtk_widget_set_margin_end (alignment, 4);
    gtk_widget_set_margin_top (alignment, 4);
    gtk_widget_set_margin_bottom (alignment, 4);

    GtkWidget *label;
    label = gtk_label_new_with_mnemonic (_(entry->label));
    gtk_label_set_xalign (GTK_LABEL (label), 0.0);
    gtk_label_set_yalign (GTK_LABEL (label), 0.5);
    gtk_widget_set_margin_start (label, 4);
    gtk_widget_set_margin_end (label, 4);
    gtk_box_append (GTK_BOX (alignment), label);

    entry->widget = gtk_combo_box_text_new ();
    gtk_label_set_mnemonic_widget (GTK_LABEL (label),
                                   GTK_WIDGET (entry->widget));
    gtk_grid_attach (GTK_GRID (table), GTK_WIDGET (entry->widget), 1, idx, 1, 1);
    gtk_widget_set_margin_start (GTK_WIDGET (entry->widget), 4);
    gtk_widget_set_margin_end (GTK_WIDGET (entry->widget), 4);
    gtk_widget_set_margin_top (GTK_WIDGET (entry->widget), 4);
    gtk_widget_set_margin_bottom (GTK_WIDGET (entry->widget), 4);
    g_object_set_data (G_OBJECT (entry->widget),
                       DATA_POINTER_KEY,
                       (gpointer) candidates_p);
 
    for (unsigned int i = 0; data[i].label; i++) {
        gtk_combo_box_text_append_text (GTK_COMBO_BOX_TEXT (entry->widget), _(data[i].label));
    }

    gtk_combo_box_set_active (GTK_COMBO_BOX (entry->widget), 0);

    g_signal_connect (G_OBJECT (entry->widget), "changed",
                      G_CALLBACK (on_default_option_menu_changed),
                      entry);
    
    g_object_set_data (G_OBJECT (entry->widget), "alignment-widget",
                       (gpointer) alignment);
    g_object_set_data (G_OBJECT (entry->widget), "label-widget",
                       (gpointer) label);

    if (entry->tooltip)
        gtk_widget_set_tooltip_text (GTK_WIDGET (entry->widget), _(entry->tooltip));
        
    return GTK_WIDGET (entry->widget);
}

GtkWidget *
create_key_select_button (const char *config_key, GtkWidget *table, int idx)
{
    StringConfigData *entry = find_string_config_entry (config_key);
    if (!entry)
        return NULL;

    GtkWidget *button = gtk_button_new_with_label ("...");
    gtk_grid_attach (GTK_GRID (table), button, 2, idx, 1, 1);
    gtk_widget_set_margin_start (button, 4);
    gtk_widget_set_margin_end (button, 4);
    gtk_widget_set_margin_top (button, 4);
    gtk_widget_set_margin_bottom (button, 4);
    g_signal_connect ((gpointer) button, "clicked",
                      G_CALLBACK (on_default_key_selection_clicked),
                      entry);

    return button;
}

GtkWidget *
create_color_button (const char *config_key)
{
    ColorConfigData *entry = find_color_config_entry (config_key);
    if (!entry)
        return NULL;

    GtkWidget *hbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_widget_set_margin_start (hbox, 4);
    gtk_widget_set_margin_end (hbox, 4);
    gtk_widget_set_margin_top (hbox, 4);
    gtk_widget_set_margin_bottom (hbox, 4);

    GtkWidget *label = NULL;
    if (entry->label) {
        label = gtk_label_new_with_mnemonic (_(entry->label));
        gtk_box_append (GTK_BOX (hbox), label);
        gtk_widget_set_margin_start (label, 2);
        gtk_widget_set_margin_end (label, 2);
    }

    entry->widget = scim_anthy_color_button_new ();
    gtk_widget_set_size_request (GTK_WIDGET (entry->widget), 32, 24);
    g_signal_connect (G_OBJECT (entry->widget), "color-changed",
                      G_CALLBACK (on_color_button_changed),
                      entry);
    gtk_box_append (GTK_BOX (hbox), GTK_WIDGET (entry->widget));
    gtk_widget_set_margin_start (GTK_WIDGET (entry->widget), 2);
    gtk_widget_set_margin_end (GTK_WIDGET (entry->widget), 2);

    if (label)
        gtk_label_set_mnemonic_widget (GTK_LABEL (label),
                                       GTK_WIDGET (entry->widget));

    if (entry->tooltip)
        gtk_widget_set_tooltip_text (GTK_WIDGET (entry->widget), _(entry->tooltip));
        
    return hbox;
}

static void
append_key_bindings (GtkTreeView *treeview, gint idx, const gchar *filter)
{
    GtkListStore *store = GTK_LIST_STORE (gtk_tree_view_get_model (treeview));
    KeyEventList keys1, keys2;
    
    if (filter && *filter)
        scim_string_to_key_list (keys1, filter);

    if (idx < 0 || idx >= (gint) __key_conf_pages_num)
        return;

    for (unsigned int i = 0; __key_conf_pages[idx].data[i].key; i++) {
        if (filter && *filter) {
            scim_string_to_key_list (
                keys2,
                __key_conf_pages[idx].data[i].value.c_str());
            KeyEventList::const_iterator kit;
            bool found = true;
            for (kit = keys1.begin (); kit != keys1.end (); kit++) {
                if (!util_match_key_event (keys2, *kit)) {
                    found = false;
                    break;
                }
            }
            if (!found)
                continue;
        }

        GtkTreeIter iter;
        gtk_list_store_append (store, &iter);
        gtk_list_store_set (
            store, &iter,
            COLUMN_LABEL, _(__key_conf_pages[idx].data[i].label),
            COLUMN_VALUE, __key_conf_pages[idx].data[i].value.c_str (),
            COLUMN_DESC,  _(__key_conf_pages[idx].data[i].tooltip),
            COLUMN_DATA, &__key_conf_pages[idx].data[i],
            -1);
    }
}

typedef void (*KeysSelectedFunc) (const gchar *keys, gpointer user_data);

struct KeySelectionRequest
{
    KeysSelectedFunc func;
    gpointer         user_data;
};

static void
on_key_selection_dialog_response (ScimKeySelectionDialog *dialog,
                                  gint                    response,
                                  gpointer                user_data)
{
    KeySelectionRequest *req = static_cast<KeySelectionRequest *> (user_data);

    if (response == SCIM_KEY_SELECTION_RESPONSE_OK) {
        const gchar *keys = scim_key_selection_dialog_get_keys (dialog);
        req->func (keys ? keys : "", req->user_data);
    }

    delete req;
    gtk_window_destroy (GTK_WINDOW (dialog));
}

// GTK4 has no gtk_dialog_run (); func is called once the user accepts.
static void
run_key_selection_dialog (GtkWidget        *parent,
                          const char       *title,
                          const char       *keys,
                          KeysSelectedFunc  func,
                          gpointer          user_data)
{
    GtkWidget *dialog = scim_key_selection_dialog_new (title);
    KeySelectionRequest *req = new KeySelectionRequest;
    req->func      = func;
    req->user_data = user_data;

    scim_key_selection_dialog_set_keys (SCIM_KEY_SELECTION_DIALOG (dialog), keys);

    GtkRoot *root = parent ? gtk_widget_get_root (parent) : NULL;
    if (root && GTK_IS_WINDOW (root))
        gtk_window_set_transient_for (GTK_WINDOW (dialog), GTK_WINDOW (root));
    gtk_window_set_modal (GTK_WINDOW (dialog), TRUE);
    gtk_window_set_destroy_with_parent (GTK_WINDOW (dialog), TRUE);

    g_signal_connect (dialog, "response",
                      G_CALLBACK (on_key_selection_dialog_response), req);
    gtk_window_present (GTK_WINDOW (dialog));
}

static void
key_list_view_keys_selected (const gchar *keys, gpointer user_data)
{
    StringConfigData *data = static_cast<StringConfigData *> (user_data);

    if (!strcmp (keys, data->value.c_str ()))
        return;

    data->value = keys;

    // The list may have been refiltered while the dialog was open, so find
    // the row again instead of keeping an iter.
    GtkTreeModel *model = gtk_tree_view_get_model (
        GTK_TREE_VIEW (__widget_key_list_view));
    GtkTreeIter iter;
    gboolean valid = gtk_tree_model_get_iter_first (model, &iter);
    while (valid) {
        StringConfigData *row_data = NULL;
        gtk_tree_model_get (model, &iter, COLUMN_DATA, &row_data, -1);
        if (row_data == data) {
            gtk_list_store_set (GTK_LIST_STORE (model), &iter,
                                COLUMN_VALUE, data->value.c_str (),
                                -1);
            break;
        }
        valid = gtk_tree_model_iter_next (model, &iter);
    }

    gtk_combo_box_set_active (GTK_COMBO_BOX (__widget_key_theme_menu),
                              KEY_THEME_INDEX_USER_DEFINED);
    data->changed = true;
    __config_changed = true;
}

static void
key_list_view_popup_key_selection (GtkTreeView *treeview)
{
    GtkTreeModel *model = gtk_tree_view_get_model (treeview);
    GtkTreePath *treepath = NULL;
    GtkTreeIter iter;

    gtk_tree_view_get_cursor (treeview, &treepath, NULL);
    if (!treepath) return;
    gtk_tree_model_get_iter (model, &iter, treepath);
    gtk_tree_path_free (treepath);

    StringConfigData *data;
    gtk_tree_model_get (model, &iter,
                        COLUMN_DATA, &data,
                        -1);
    if (data)
        run_key_selection_dialog (GTK_WIDGET (treeview), _(data->title),
                                  data->value.c_str (),
                                  key_list_view_keys_selected, data);
}

static GtkWidget *
create_common_page (void)
{
    GtkWidget *vbox, *table, *widget, *label;

    vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_margin_start (vbox, 8);
    gtk_widget_set_margin_end (vbox, 8);
    gtk_widget_set_margin_top (vbox, 8);
    gtk_widget_set_margin_bottom (vbox, 8);

    table = gtk_grid_new ();
    gtk_box_append (GTK_BOX (vbox), table);

    /* default modes label */
    create_subgroup_label (_("<b>Default Modes</b>"), GTK_WIDGET (table), 0);

    /* input mode */
    widget = create_option_menu (SCIM_ANTHY_CONFIG_INPUT_MODE,
                                 (gpointer) &input_modes,
                                 GTK_WIDGET (table), 1);
    set_left_padding (widget, 20);

    /* typing method */
    widget = create_option_menu (SCIM_ANTHY_CONFIG_TYPING_METHOD,
                                 (gpointer) &typing_methods,
                                 GTK_WIDGET (table), 2);
    set_left_padding (widget, 20);

    /* conversion mode */
    widget = create_option_menu (SCIM_ANTHY_CONFIG_CONVERSION_MODE,
                                 (gpointer) &conversion_modes,
                                 GTK_WIDGET (table), 3);
    set_left_padding (widget, 20);

#if 0
    /* behavior on focus out */
    widget = create_option_menu (SCIM_ANTHY_CONFIG_BEHAVIOR_ON_FOCUS_OUT,
                                 (gpointer) &behavior_on_focus_out,
                                 GTK_WIDGET (table), 4);
#endif

    // padding
    label = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_widget_set_size_request (label, -1, 4);
    gtk_grid_attach (GTK_GRID (table), label, 0, 4, 4, 1);
    gtk_widget_set_margin_start (label, 4);
    gtk_widget_set_margin_end (label, 4);
    gtk_widget_set_margin_top (label, 4);
    gtk_widget_set_margin_bottom (label, 4);

    /* Prediction label */
    create_subgroup_label (_("<b>Input Prediction</b>"), GTK_WIDGET (table), 5);

    /* predict while inputting */
    widget = create_check_button (SCIM_ANTHY_CONFIG_PREDICT_ON_INPUT,
                                  GTK_WIDGET (table), 6);
    set_left_padding (widget, 20);

    /* use direct select keys */
    widget = create_check_button (SCIM_ANTHY_CONFIG_USE_DIRECT_KEY_ON_PREDICT,
                                  GTK_WIDGET (table), 7);
    set_left_padding (widget, 20);

    return vbox;
}

static GtkWidget *
create_symbols_page (void)
{
    GtkWidget *vbox, *table, *widget;

    vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_margin_start (vbox, 8);
    gtk_widget_set_margin_end (vbox, 8);
    gtk_widget_set_margin_top (vbox, 8);
    gtk_widget_set_margin_bottom (vbox, 8);

    table = gtk_grid_new ();
    gtk_box_append (GTK_BOX (vbox), table);

    /* period style */
    widget = create_option_menu (SCIM_ANTHY_CONFIG_PERIOD_STYLE,
                                 (gpointer) &period_styles,
                                 GTK_WIDGET (table), 3);

    /* symbol style */
    widget = create_option_menu (SCIM_ANTHY_CONFIG_SYMBOL_STYLE,
                                 (gpointer) &symbol_styles,
                                 GTK_WIDGET (table), 4);

    /* space_style */
    widget = create_option_menu (SCIM_ANTHY_CONFIG_SPACE_TYPE,
                                 (gpointer) &space_types,
                                 GTK_WIDGET (table), 5);

    /* ten key_style */
    widget = create_option_menu (SCIM_ANTHY_CONFIG_TEN_KEY_TYPE,
                                 (gpointer) &ten_key_types,
                                 GTK_WIDGET (table), 6);

    /* behavior on period */
    widget = create_option_menu (SCIM_ANTHY_CONFIG_BEHAVIOR_ON_PERIOD,
                                 (gpointer) &behavior_on_period,
                                 GTK_WIDGET (table), 7);

    return vbox;
}

static GtkWidget *
create_keyboard_page (void)
{
    GtkWidget *vbox, *hbox;

    vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_margin_start (vbox, 8);
    gtk_widget_set_margin_end (vbox, 8);
    gtk_widget_set_margin_top (vbox, 8);
    gtk_widget_set_margin_bottom (vbox, 8);

    hbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_widget_set_margin_start (hbox, 4);
    gtk_widget_set_margin_end (hbox, 4);
    gtk_widget_set_margin_top (hbox, 4);
    gtk_widget_set_margin_bottom (hbox, 4);
    gtk_box_append (GTK_BOX (vbox), hbox);

    // category menu
    GtkWidget *label = gtk_label_new_with_mnemonic (_("_Group:"));
    gtk_box_append (GTK_BOX (hbox), label);
    gtk_widget_set_margin_start (label, 2);
    gtk_widget_set_margin_end (label, 2);

    GtkWidget *omenu = gtk_combo_box_text_new ();
    __widget_key_categories_menu = omenu;
    gtk_box_append (GTK_BOX (hbox), omenu);
    gtk_widget_set_margin_start (omenu, 2);
    gtk_widget_set_margin_end (omenu, 2);

    gtk_label_set_mnemonic_widget (GTK_LABEL (label), omenu);

    gtk_combo_box_text_append_text
        (GTK_COMBO_BOX_TEXT (omenu),
        _("All"));

    for (unsigned int i = 0; i < __key_conf_pages_num; i++) {
        gtk_combo_box_text_append_text
            (GTK_COMBO_BOX_TEXT (omenu),
            _(__key_conf_pages[i].label));
    }

    gtk_combo_box_text_append_text
        (GTK_COMBO_BOX_TEXT (omenu),
        _("Search by key"));

    GtkWidget *entry = gtk_entry_new ();
    __widget_key_filter = entry;
    gtk_editable_set_editable (GTK_EDITABLE (entry), FALSE);
    gtk_box_append (GTK_BOX (hbox), entry);
    gtk_widget_set_hexpand (entry, TRUE);
    gtk_widget_set_margin_start (entry, 2);
    gtk_widget_set_margin_end (entry, 2);

    GtkWidget *button = gtk_button_new_with_label ("...");
    __widget_key_filter_button = button;
    g_signal_connect (G_OBJECT (button), "clicked",
                      G_CALLBACK (on_key_filter_selection_clicked), entry);
    gtk_box_append (GTK_BOX (hbox), button);
    gtk_widget_set_margin_start (button, 2);
    gtk_widget_set_margin_end (button, 2);

    // key bindings label
    hbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_widget_set_margin_start (hbox, 4);
    gtk_widget_set_margin_end (hbox, 4);
    gtk_widget_set_margin_top (hbox, 4);
    gtk_widget_set_margin_bottom (hbox, 4);
    gtk_box_append (GTK_BOX (vbox), hbox);

    label = gtk_label_new_with_mnemonic (_("_Key bindings:"));
    gtk_box_append (GTK_BOX (hbox), label);

    // key bindings view
    GtkWidget *scrwin = gtk_scrolled_window_new ();
    gtk_scrolled_window_set_has_frame (GTK_SCROLLED_WINDOW (scrwin), TRUE);
    gtk_widget_set_margin_start (scrwin, 4);
    gtk_widget_set_margin_end (scrwin, 4);
    gtk_widget_set_margin_top (scrwin, 4);
    gtk_widget_set_margin_bottom (scrwin, 4);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW (scrwin),
                                   GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
    gtk_box_append (GTK_BOX (vbox), scrwin);
    gtk_widget_set_vexpand (scrwin, TRUE);
    gtk_widget_set_margin_top (scrwin, 2);
    gtk_widget_set_margin_bottom (scrwin, 2);

    GtkListStore *store = gtk_list_store_new (N_COLUMNS,
                                              G_TYPE_STRING,
                                              G_TYPE_STRING,
                                              G_TYPE_STRING,
                                              G_TYPE_POINTER);
    GtkWidget *treeview = gtk_tree_view_new_with_model (GTK_TREE_MODEL (store));
    __widget_key_list_view = treeview;
    gtk_widget_set_size_request (treeview, -1, 130);
    gtk_scrolled_window_set_child (GTK_SCROLLED_WINDOW (scrwin), treeview);

    gtk_label_set_mnemonic_widget (GTK_LABEL (label), treeview);

    GtkCellRenderer *cell;
    GtkTreeViewColumn *column;
    cell = gtk_cell_renderer_text_new ();
    column = gtk_tree_view_column_new_with_attributes (_("Feature"), cell,
                                                       "text", COLUMN_LABEL,
                                                       NULL);
    gtk_tree_view_column_set_sizing(column, GTK_TREE_VIEW_COLUMN_FIXED);
    gtk_tree_view_column_set_fixed_width (column, 120);
    gtk_tree_view_column_set_resizable(column, TRUE);
    gtk_tree_view_append_column(GTK_TREE_VIEW(treeview), column);

    cell = gtk_cell_renderer_text_new ();
    column = gtk_tree_view_column_new_with_attributes (_("Key Bindings"), cell,
                                                       "text", COLUMN_VALUE,
                                                       NULL);
    gtk_tree_view_column_set_fixed_width (column, 200);
    gtk_tree_view_column_set_resizable(column, TRUE);
    gtk_tree_view_append_column(GTK_TREE_VIEW(treeview), column);

    cell = gtk_cell_renderer_text_new ();
    column = gtk_tree_view_column_new_with_attributes (_("Description"), cell,
                                                       "text", COLUMN_DESC,
                                                       NULL);
    gtk_tree_view_append_column(GTK_TREE_VIEW(treeview), column);

    GtkTreeSelection *selection;
    selection = gtk_tree_view_get_selection (GTK_TREE_VIEW (treeview));

    // connect signals
    g_signal_connect (G_OBJECT (omenu), "changed",
                      G_CALLBACK (on_key_category_menu_changed), treeview);
    g_signal_connect (G_OBJECT (treeview), "row-activated",
                      G_CALLBACK (on_key_list_view_row_activated), NULL);
    g_signal_connect (G_OBJECT (selection), "changed",
                      G_CALLBACK (on_key_list_selection_changed), treeview);

    hbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_widget_set_margin_start (hbox, 4);
    gtk_widget_set_margin_end (hbox, 4);
    gtk_widget_set_margin_top (hbox, 4);
    gtk_widget_set_margin_bottom (hbox, 4);
    gtk_box_append (GTK_BOX (vbox), hbox);

    // for key bind theme
    label = gtk_label_new_with_mnemonic (_("Key bindings _theme:"));
    gtk_box_append (GTK_BOX (hbox), label);
    gtk_widget_set_margin_start (label, 2);
    gtk_widget_set_margin_end (label, 2);

    omenu = gtk_combo_box_text_new ();
    __widget_key_theme_menu = omenu;
    g_signal_connect (G_OBJECT (omenu), "changed",
                      G_CALLBACK (on_key_theme_menu_changed), NULL);
    gtk_box_append (GTK_BOX (hbox), omenu);
    gtk_widget_set_margin_start (omenu, 2);
    gtk_widget_set_margin_end (omenu, 2);

    gtk_label_set_mnemonic_widget (GTK_LABEL(label), omenu);

    // edit button
    button = gtk_button_new_with_mnemonic (_("_Choose keys..."));
    __widget_choose_keys_button = button;
    g_signal_connect (G_OBJECT (button), "clicked",
                      G_CALLBACK (on_choose_keys_button_clicked), treeview);
    gtk_box_append (GTK_BOX (hbox), button);
    gtk_widget_set_hexpand (button, TRUE);
    gtk_widget_set_halign (button, GTK_ALIGN_END);
    gtk_widget_set_margin_start (button, 2);
    gtk_widget_set_margin_end (button, 2);
    gtk_widget_set_sensitive (button, false);

    // clean
    g_object_unref (G_OBJECT (store));

    return vbox;
}

static GtkWidget *
create_learning_page ()
{
    GtkWidget *vbox, *table, *widget, *label;

    vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_margin_start (vbox, 8);
    gtk_widget_set_margin_end (vbox, 8);
    gtk_widget_set_margin_top (vbox, 8);
    gtk_widget_set_margin_bottom (vbox, 8);

    table = gtk_grid_new ();
    gtk_box_append (GTK_BOX (vbox), table);

    create_subgroup_label (_("<b>Enable/Disable Learning</b>"),
                           GTK_WIDGET (table), 0);

    /* maual commit */
    widget = create_check_button (SCIM_ANTHY_CONFIG_LEARN_ON_MANUAL_COMMIT,
                                  GTK_WIDGET (table), 1);
    set_left_padding (widget, 20);

    /* auto commit */
    widget = create_check_button (SCIM_ANTHY_CONFIG_LEARN_ON_AUTO_COMMIT,
                                  GTK_WIDGET (table), 2);
    set_left_padding (widget, 20);

    // padding
    label = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_widget_set_size_request (label, -1, 4);
    gtk_grid_attach (GTK_GRID (table), label, 0, 3, 4, 1);
    gtk_widget_set_margin_start (label, 4);
    gtk_widget_set_margin_end (label, 4);
    gtk_widget_set_margin_top (label, 4);
    gtk_widget_set_margin_bottom (label, 4);

    /* key preference */
    create_subgroup_label (_("<b>Key Preferences to Commit "
                             "with Reversing Learning Preference</b>"),
                           GTK_WIDGET (table), 4);

    StringConfigData *entries[3];
    entries [0] = find_string_config_entry (
        SCIM_ANTHY_CONFIG_COMMIT_REVERSE_LEARN_KEY);
    entries [1] = find_string_config_entry (
        SCIM_ANTHY_CONFIG_COMMIT_FIRST_SEGMENT_REVERSE_LEARN_KEY);
    entries [2] = find_string_config_entry (
        SCIM_ANTHY_CONFIG_COMMIT_SELECTED_SEGMENT_REVERSE_LEARN_KEY);

    for (unsigned int i = 0;
         i < sizeof (entries) / sizeof (StringConfigData*);
         i++)
    {
        StringConfigData *entry = entries[i];
        widget = create_entry (entry->key, GTK_WIDGET (table), i + 5);
        set_left_padding (widget, 20);
        gtk_editable_set_editable (GTK_EDITABLE (widget), FALSE);
        create_key_select_button (entry->key, GTK_WIDGET (table), i + 5);
    }

    return vbox;
}

static GtkWidget *
create_dict_page (void)
{
    GtkWidget *table, *button;
    StringConfigData *entry;

    table = gtk_grid_new ();
    gtk_widget_set_margin_start (table, 8);
    gtk_widget_set_margin_end (table, 8);
    gtk_widget_set_margin_top (table, 8);
    gtk_widget_set_margin_bottom (table, 8);

    // encoding of dictionary
    create_option_menu (SCIM_ANTHY_CONFIG_DICT_ENCODING,
                        (gpointer) &dict_encoding,
                        GTK_WIDGET (table), 0);

    // dict admin command
    create_entry (SCIM_ANTHY_CONFIG_DICT_ADMIN_COMMAND,
                  GTK_WIDGET (table), 1);
    entry = find_string_config_entry (SCIM_ANTHY_CONFIG_DICT_ADMIN_COMMAND);

    button = gtk_button_new_with_mnemonic (_("_Launch"));
    gtk_grid_attach (GTK_GRID (table), GTK_WIDGET (button), 2, 1, 1, 1);
    gtk_widget_set_margin_start (GTK_WIDGET (button), 4);
    gtk_widget_set_margin_end (GTK_WIDGET (button), 4);
    gtk_widget_set_margin_top (GTK_WIDGET (button), 4);
    gtk_widget_set_margin_bottom (GTK_WIDGET (button), 4);
    g_signal_connect (G_OBJECT (button), "clicked",
                      G_CALLBACK (on_dict_launch_button_clicked), entry);
    //gtk_widget_show (button);

    // add word command
    create_entry (SCIM_ANTHY_CONFIG_ADD_WORD_COMMAND,
                  GTK_WIDGET (table), 2);
    entry = find_string_config_entry (SCIM_ANTHY_CONFIG_ADD_WORD_COMMAND);

    button = gtk_button_new_with_mnemonic (_("_Launch"));
    gtk_grid_attach (GTK_GRID (table), GTK_WIDGET (button), 2, 2, 1, 1);
    gtk_widget_set_margin_start (GTK_WIDGET (button), 4);
    gtk_widget_set_margin_end (GTK_WIDGET (button), 4);
    gtk_widget_set_margin_top (GTK_WIDGET (button), 4);
    gtk_widget_set_margin_bottom (GTK_WIDGET (button), 4);
    g_signal_connect (G_OBJECT (button), "clicked",
                      G_CALLBACK (on_dict_launch_button_clicked), entry);
    //gtk_widget_show (button);

    // add yomi option
    create_entry (SCIM_ANTHY_CONFIG_ADD_WORD_COMMAND_YOMI_OPTION,
                  GTK_WIDGET(table), 3);
    entry = find_string_config_entry (SCIM_ANTHY_CONFIG_ADD_WORD_COMMAND_YOMI_OPTION);

    return table;
}

static GtkWidget *
create_candidates_window_page (void)
{
    GtkWidget *vbox, *widget, *widget2, *table;

    vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_margin_start (vbox, 8);
    gtk_widget_set_margin_end (vbox, 8);
    gtk_widget_set_margin_top (vbox, 8);
    gtk_widget_set_margin_bottom (vbox, 8);

    table = gtk_grid_new ();
    gtk_box_append (GTK_BOX (vbox), table);

    /* use custom lookup window */
    widget = create_check_button (SCIM_ANTHY_CONFIG_USE_CUSTOM_LOOKUP_WINDOW,
                                  GTK_WIDGET (table), 0);

    /* show diction */
    widget2 = create_check_button (SCIM_ANTHY_CONFIG_ENABLE_DICTION,
                                   GTK_WIDGET (table), 1);
    set_left_padding (widget2, 20);
    gtk_widget_set_sensitive (
        widget2,
        SCIM_ANTHY_CONFIG_USE_CUSTOM_LOOKUP_WINDOW_DEFAULT);

    g_signal_connect (G_OBJECT (widget), "toggled",
                      G_CALLBACK (on_use_custom_lookup_window_toggled),
                      widget2);

    /* show candidates label */
    create_check_button (SCIM_ANTHY_CONFIG_SHOW_CANDIDATES_LABEL,
                         GTK_WIDGET (table), 2);

    /* close candidate window on select */
    create_check_button (SCIM_ANTHY_CONFIG_CLOSE_CAND_WIN_ON_SELECT,
                         GTK_WIDGET (table), 3);

    /* number of triggers until show candidates window */
    create_spin_button (SCIM_ANTHY_CONFIG_CAND_WIN_PAGE_SIZE,
                        GTK_WIDGET (table), 4);

    /* number of triggers until show candidates window */
    create_spin_button (SCIM_ANTHY_CONFIG_N_TRIGGERS_TO_SHOW_CAND_WIN,
                        GTK_WIDGET (table), 5);

    return vbox;
}

static GtkWidget *
create_toolbar_page (void)
{
    GtkWidget *vbox, *table, /* *hbox, *label,*/ *widget;

    vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_margin_start (vbox, 8);
    gtk_widget_set_margin_end (vbox, 8);
    gtk_widget_set_margin_top (vbox, 8);
    gtk_widget_set_margin_bottom (vbox, 8);

    table = gtk_grid_new ();
    gtk_box_append (GTK_BOX (vbox), table);

#ifdef SCIM_ANTHY_BUILD_TRAY
    /* tray icon */
    create_check_button (SCIM_ANTHY_CONFIG_SHOW_TRAY_ICON,
                         GTK_WIDGET (table), 0);
#endif

    /* show/hide toolbar label */
    create_check_button (SCIM_ANTHY_CONFIG_SHOW_INPUT_MODE_LABEL,
                         GTK_WIDGET (table), 1);

    create_check_button (SCIM_ANTHY_CONFIG_SHOW_TYPING_METHOD_LABEL,
                         GTK_WIDGET (table), 2);

    create_check_button (SCIM_ANTHY_CONFIG_SHOW_CONVERSION_MODE_LABEL,
                         GTK_WIDGET (table), 3);

    create_check_button (SCIM_ANTHY_CONFIG_SHOW_PERIOD_STYLE_LABEL,
                         GTK_WIDGET (table), 4);

    create_check_button (SCIM_ANTHY_CONFIG_SHOW_SYMBOL_STYLE_LABEL,
                         GTK_WIDGET (table), 5);

    /* dictionary menu */
    widget = create_check_button (SCIM_ANTHY_CONFIG_SHOW_DICT_LABEL,
                                  GTK_WIDGET (table), 6);
    g_signal_connect ((gpointer) widget, "toggled",
                      G_CALLBACK (on_dict_menu_label_toggled),
                      NULL);

#if 0
    hbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_box_append (GTK_BOX (vbox), hbox);
    gtk_widget_set_margin_top (hbox, 2);
    gtk_widget_set_margin_bottom (hbox, 2);
    label = gtk_label_new ("    ");
    gtk_box_append (GTK_BOX (hbox), label);

    widget = create_check_button (SCIM_ANTHY_CONFIG_SHOW_DICT_ADMIN_LABEL);
    gtk_box_append (GTK_BOX (hbox), widget);

    widget = create_check_button (SCIM_ANTHY_CONFIG_SHOW_ADD_WORD_LABEL);
    gtk_box_append (GTK_BOX (hbox), widget);
#endif

    // set initial state
    on_dict_menu_label_toggled (GTK_CHECK_BUTTON (widget), NULL);

    return vbox;
}

static GtkWidget *
create_colors_page (void)
{
    GtkWidget *vbox, *table, *omenu, *widget, *hbox; 

    vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_margin_start (vbox, 8);
    gtk_widget_set_margin_end (vbox, 8);
    gtk_widget_set_margin_top (vbox, 8);
    gtk_widget_set_margin_bottom (vbox, 8);

    table = gtk_grid_new ();
    gtk_box_append (GTK_BOX (vbox), table);

    /* preedit style */
    omenu = create_option_menu (SCIM_ANTHY_CONFIG_PREEDIT_STYLE,
                                &preedit_style, GTK_WIDGET (table), 0);

    /* preedit color */
    hbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 0);
    widget = create_color_button (SCIM_ANTHY_CONFIG_PREEDIT_FG_COLOR);
    gtk_box_append (GTK_BOX (hbox), widget);
    gtk_grid_attach (GTK_GRID (table), hbox, 2, 0, 1, 1);
    gtk_widget_set_margin_start (hbox, 4);
    gtk_widget_set_margin_end (hbox, 4);
    gtk_widget_set_margin_top (hbox, 4);
    gtk_widget_set_margin_bottom (hbox, 4);
    gtk_widget_set_sensitive (hbox, FALSE);

    g_signal_connect (G_OBJECT (omenu), "changed",
                      G_CALLBACK (on_preedit_style_menu_changed), hbox);
    
    /* conversion style */
    omenu = create_option_menu (SCIM_ANTHY_CONFIG_CONVERSION_STYLE,
                                &preedit_style, GTK_WIDGET (table), 1);

    /* conversion color */
    hbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 0);
    widget = create_color_button (SCIM_ANTHY_CONFIG_CONVERSION_FG_COLOR);
    gtk_box_append (GTK_BOX (hbox), widget);
    gtk_grid_attach (GTK_GRID (table), hbox, 2, 1, 1, 1);
    gtk_widget_set_margin_start (hbox, 4);
    gtk_widget_set_margin_end (hbox, 4);
    gtk_widget_set_margin_top (hbox, 4);
    gtk_widget_set_margin_bottom (hbox, 4);
    gtk_widget_set_sensitive (hbox, FALSE);
    
    g_signal_connect (G_OBJECT (omenu), "changed",
                      G_CALLBACK (on_preedit_style_menu_changed), hbox);
    
    /* selected segment style */
    omenu = create_option_menu (SCIM_ANTHY_CONFIG_SELECTED_SEGMENT_STYLE,
                                &preedit_style, GTK_WIDGET (table), 2);

    /* selected segment color */
    hbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 0);
    widget = create_color_button (SCIM_ANTHY_CONFIG_SELECTED_SEGMENT_FG_COLOR);
    gtk_box_append (GTK_BOX (hbox), widget);
    gtk_grid_attach (GTK_GRID (table), hbox, 2, 2, 1, 1);
    gtk_widget_set_margin_start (hbox, 4);
    gtk_widget_set_margin_end (hbox, 4);
    gtk_widget_set_margin_top (hbox, 4);
    gtk_widget_set_margin_bottom (hbox, 4);
    gtk_widget_set_sensitive (hbox, FALSE);

    g_signal_connect (G_OBJECT (omenu), "changed",
                      G_CALLBACK (on_preedit_style_menu_changed), hbox);
    
    return vbox;
}

static GtkWidget *
create_about_page ()
{
    GtkWidget *vbox, *label;
    gchar str[256];

    vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 0);

    g_snprintf (
        str, 256,
        _("<span size=\"20000\">"
          "%s-%s"
          "</span>\n\n"

          "<span size=\"16000\" style=\"italic\">"
          "A Japanese input method module\nfor SCIM using Anthy"
          "</span>\n\n\n\n"

          "<span size=\"12000\">"
          "Copyright 2005-2006, Takuro Ashie &lt;ashie@homa.ne.jp&gt;"
          "</span>"),
        PACKAGE, PACKAGE_VERSION);

    label = gtk_label_new (NULL);
    gtk_label_set_justify (GTK_LABEL (label), GTK_JUSTIFY_CENTER);
    gtk_label_set_markup (GTK_LABEL (label), str);
    gtk_box_append (GTK_BOX (vbox), label);
    gtk_widget_set_vexpand (label, TRUE);

    return vbox;
}

static GtkWidget *
create_setup_window (void)
{
    static GtkWidget *window = NULL;

    if (!window) {
        GtkWidget *notebook = gtk_notebook_new();
        gtk_notebook_popup_enable(GTK_NOTEBOOK(notebook));
        window = notebook;
        gtk_notebook_set_scrollable (GTK_NOTEBOOK (notebook), TRUE);

        // Create the common page.
        GtkWidget *page = create_common_page ();
        GtkWidget *label = gtk_label_new (_("Common"));
        gtk_notebook_append_page (GTK_NOTEBOOK (notebook), page, label);

        // Create the symbols page.
        page = create_symbols_page ();
        label = gtk_label_new (_("Symbols"));
        gtk_notebook_append_page (GTK_NOTEBOOK (notebook), page, label);

        // Create the key bind page.
        page = create_keyboard_page ();
        label = gtk_label_new (_("Key Bindings"));
        gtk_notebook_append_page (GTK_NOTEBOOK (notebook), page, label);

        // Create the romaji page.
        page = romaji_page_create_ui ();
        label = gtk_label_new (_("Romaji Typing"));
        gtk_notebook_append_page (GTK_NOTEBOOK (notebook), page, label);

        // Create the kana page.
        page = kana_page_create_ui ();
        label = gtk_label_new (_("Kana Typing"));
        gtk_notebook_append_page (GTK_NOTEBOOK (notebook), page, label);

        // Create the learning page.
        page = create_learning_page ();
        label = gtk_label_new (_("Learning"));
        gtk_notebook_append_page (GTK_NOTEBOOK (notebook), page, label);

        // Create the dictionary page.
        page = create_dict_page ();
        label = gtk_label_new (_("Dictionary"));
        gtk_notebook_append_page (GTK_NOTEBOOK (notebook), page, label);

        // Create the candidates widnow page.
        page = create_candidates_window_page ();
        label = gtk_label_new (_("Candidates Window"));
        gtk_notebook_append_page (GTK_NOTEBOOK (notebook), page, label);

        // Create the toolbar page.
        page = create_toolbar_page ();
        label = gtk_label_new (_("Toolbar"));
        gtk_notebook_append_page (GTK_NOTEBOOK (notebook), page, label);

        // Create the colors page.
        page = create_colors_page ();
        label = gtk_label_new (_("Colors"));
        gtk_notebook_append_page (GTK_NOTEBOOK (notebook), page, label);

        // Create the about page.
        page = create_about_page ();
        label = gtk_label_new (_("About"));
        gtk_notebook_append_page (GTK_NOTEBOOK (notebook), page, label);

        // for preventing enabling left arrow.
        gtk_notebook_set_current_page (GTK_NOTEBOOK (notebook), 1);
        gtk_notebook_set_current_page (GTK_NOTEBOOK (notebook), 0);

        setup_widget_value ();
    }

    return window;
}

static void
setup_combo_value (GtkWidget *combo, const String & str)
{
    ComboConfigCandidate *data
        = static_cast<ComboConfigCandidate*>
        (g_object_get_data (G_OBJECT (gtk_combo_box_get_child (GTK_COMBO_BOX (combo))),
                            DATA_POINTER_KEY));

    gint default_index = -1;
    for (unsigned int i = 0; data[i].label; i++) {
        gtk_combo_box_text_append_text (GTK_COMBO_BOX_TEXT (combo), _(data[i].label));
        if (!strcmp (data[i].data, str.c_str ()))
            default_index = i;
    }
    if (default_index != -1)
        gtk_combo_box_set_active (GTK_COMBO_BOX (combo), default_index);
}

static void
setup_option_menu_value (GtkWidget *omenu, const String & str)
{
    ComboConfigCandidate *data
        = static_cast<ComboConfigCandidate*>
        (g_object_get_data (G_OBJECT (omenu), DATA_POINTER_KEY));

    for (unsigned int i = 0; data[i].label; i++) {
        if (!strcmp (data[i].data, str.c_str ())) {
            gtk_combo_box_set_active (GTK_COMBO_BOX (omenu), i);
            return;
        }
    }
}

static void
setup_key_theme_menu (GtkWidget *omenu)
{
    gtk_combo_box_text_remove_all (GTK_COMBO_BOX_TEXT (omenu));
    theme_menu_append (omenu, KEY_THEME_INDEX_USER_DEFINED, _("User defined"));
    theme_menu_append (omenu, KEY_THEME_INDEX_DEFAULT, _("Default"));

    gint active_index = KEY_THEME_INDEX_DEFAULT;
    bool check_list = false;
    if (__config_key_theme_file == __user_style_file.get_file_name () ||
        __config_key_theme      == __user_style_file.get_title ()) {
        active_index = KEY_THEME_INDEX_USER_DEFINED;
    } else {
        check_list = true;
    }

    StyleFiles::iterator it;
    gint i;
    for (i = 0, it = __style_list.begin ();
         it != __style_list.end ();
         i++, it++)
    {
        const char *section_name = "KeyBindings";
        StyleLines section;
        if (!it->get_entry_list (section, section_name))
            continue;

        theme_menu_append (omenu, i + 2, _(it->get_title().c_str()));

        if (check_list) {
            if (it->get_file_name () == __config_key_theme_file) {
                active_index = i + 2; // 2: user-define + default
                check_list = false;
            }
        }
    }

    theme_menu_set_active (omenu, active_index);
    
}

static void
setup_widget_value (void)
{
    for (unsigned int i = 0; config_bool_common[i].key; i++) {
        BoolConfigData &entry = config_bool_common[i];
        if (entry.widget)
            gtk_check_button_set_active (GTK_CHECK_BUTTON (entry.widget),
                                          entry.value);
    }

    for (unsigned int i = 0; config_int_common[i].key; i++) {
        IntConfigData &entry = config_int_common[i];
        if (entry.widget)
            gtk_spin_button_set_value (GTK_SPIN_BUTTON (entry.widget),
                                       entry.value);
    }

    for (unsigned int i = 0; config_string_common[i].key; i++) {
        StringConfigData &entry = config_string_common[i];
        if (entry.widget && GTK_IS_COMBO_BOX (entry.widget)) {
            setup_option_menu_value (GTK_WIDGET (entry.widget), entry.value);

        } else if (entry.widget && GTK_IS_COMBO_BOX (entry.widget)) {
            setup_combo_value (GTK_WIDGET (entry.widget), entry.value);
        } else if (entry.widget && GTK_IS_ENTRY (entry.widget)) {
            // GTK 4 emits "changed" mid-update and the handler rewrites
            // the source string, so pass a copy.
            const String text = entry.value;
            gtk_editable_set_text (GTK_EDITABLE (entry.widget), text.c_str ());
        }
    }

    for (unsigned int j = 0; j < __key_conf_pages_num; j++) {
        for (unsigned int i = 0; __key_conf_pages[j].data[i].key; i++) {
            if (__key_conf_pages[j].data[i].widget) {
                const String text = __key_conf_pages[j].data[i].value;
                gtk_editable_set_text (GTK_EDITABLE (__key_conf_pages[j].data[i].widget),
                                       text.c_str ());
            }
        }
    }
    
    for (unsigned int i = 0; config_color_common[i].fg_key; i++) {
        ColorConfigData &entry = config_color_common[i];
        if (entry.widget) {
            scim_anthy_color_button_set_colors (SCIM_ANTHY_COLOR_BUTTON (entry.widget),
                                                entry.fg_value, entry.bg_value);
        }
    }

    gtk_combo_box_set_active
        (GTK_COMBO_BOX (__widget_key_categories_menu),
         KEY_CATEGORY_INDEX_ALL);
    GtkTreeView *treeview = GTK_TREE_VIEW (__widget_key_list_view);
    GtkListStore *store = GTK_LIST_STORE (gtk_tree_view_get_model (treeview));
    gtk_list_store_clear (store);
    for (unsigned int i = 0; i < __key_conf_pages_num; i++)
        append_key_bindings (treeview, i, NULL);
    gtk_widget_set_sensitive (__widget_key_filter, FALSE);
    gtk_widget_set_sensitive (__widget_key_filter_button, FALSE);

    // setup option menu
    setup_key_theme_menu (__widget_key_theme_menu);
}

bool operator < (const StyleFile &left, const StyleFile &right)
{
    if (const_cast<StyleFile&>(left).get_title() <
        const_cast<StyleFile&>(right).get_title())
    {
        return true;
    }
    return false;
}

bool operator > (const StyleFile &left, const StyleFile &right)
{
    if (const_cast<StyleFile&>(left).get_title() >
        const_cast<StyleFile&>(right).get_title())
    {
        return true;
    }
    return false;
}

static void
load_style_files (const char *dirname)
{
    GDir *dir;
    GError *error = NULL;
    const gchar *entry;

    // load system wide style files
    dir = g_dir_open (dirname, 0, &error);
    if (error)
    {
        //g_warning ("%s", error->message);
        g_error_free (error);
    }

    if (dir) {
        while ((entry = g_dir_read_name (dir)))
        {
            String file = dirname;
            file += SCIM_PATH_DELIM_STRING;
            file += entry;

            // FIXME! check duplicates
            __style_list.push_back (StyleFile ());
            StyleFile &style = __style_list.back ();
            bool success = style.load (file.c_str ());
            if (!success)
                __style_list.pop_back ();
        }
        g_dir_close (dir);
    }
    std::sort(__style_list.begin(), __style_list.end());
}

static void
load_config (const ConfigPointer &config)
{
    if (config.null ())
        return;

    __style_list.clear ();

    load_style_files (SCIM_ANTHY_STYLEDIR);
    load_style_files (user_style_dir_name ().c_str ());

    __user_style_file.load (user_style_file_name ().c_str ());

    __config_key_theme
        = config->read (String (SCIM_ANTHY_CONFIG_KEY_THEME),
                        String (SCIM_ANTHY_CONFIG_KEY_THEME_DEFAULT));
    __config_key_theme_file
        = config->read (String (SCIM_ANTHY_CONFIG_KEY_THEME_FILE),
                        String (SCIM_ANTHY_CONFIG_KEY_THEME_FILE_DEFAULT));

    for (unsigned int i = 0; config_bool_common[i].key; i++) {
        BoolConfigData &entry = config_bool_common[i];
        entry.value = config->read (String (entry.key), entry.value);
    }

    for (unsigned int i = 0; config_int_common[i].key; i++) {
        IntConfigData &entry = config_int_common[i];
        entry.value = config->read (String (entry.key), entry.value);
    }

    for (unsigned int i = 0; config_string_common[i].key; i++) {
        StringConfigData &entry = config_string_common[i];
        entry.value = config->read (String (entry.key), entry.value);
    }

    for (unsigned int j = 0; j < __key_conf_pages_num; j++) {
        for (unsigned int i = 0; __key_conf_pages[j].data[i].key; i++) {
            __key_conf_pages[j].data[i].value =
                config->read (String (__key_conf_pages[j].data[i].key),
                              __key_conf_pages[j].data[i].value);
        }
    }

    for (unsigned int i = 0; config_color_common[i].fg_key; i++) {
        ColorConfigData &entry = config_color_common[i];
        entry.fg_value = config->read (String (entry.fg_key), entry.fg_value);
        entry.bg_value = config->read (String (entry.bg_key), entry.bg_value);
    }

    romaji_page_load_config (config);
    kana_page_load_config (config);

    setup_widget_value ();

    for (unsigned int i = 0; config_bool_common[i].key; i++)
        config_bool_common[i].changed = false;

    for (unsigned int i = 0; config_int_common[i].key; i++)
        config_int_common[i].changed = false;

    for (unsigned int i = 0; config_string_common[i].key; i++)
        config_string_common[i].changed = false;

    for (unsigned int j = 0; j < __key_conf_pages_num; j++) {
        for (unsigned int i = 0; __key_conf_pages[j].data[i].key; i++)
            __key_conf_pages[j].data[i].changed = false;
    }

    for (unsigned int i = 0; config_color_common[i].fg_key; i++)
        config_color_common[i].changed = false;

    // Filling the theme menus reloads the selected tables; that is not a
    // user change.
    __config_changed = false;
    __style_changed  = false;
}

static void
save_config (const ConfigPointer &config)
{
    if (config.null ())
        return;

    __config_key_theme
        = config->write (String (SCIM_ANTHY_CONFIG_KEY_THEME),
                         String (__config_key_theme));
    __config_key_theme_file
        = config->write (String (SCIM_ANTHY_CONFIG_KEY_THEME_FILE),
                         String (__config_key_theme_file));

    for (unsigned int i = 0; config_bool_common[i].key; i++) {
        BoolConfigData &entry = config_bool_common[i];
        if (entry.changed)
            entry.value = config->write (String (entry.key), entry.value);
        entry.changed = false;
    }

    for (unsigned int i = 0; config_int_common[i].key; i++) {
        IntConfigData &entry = config_int_common[i];
        if (entry.changed)
            entry.value = config->write (String (entry.key), entry.value);
        entry.changed = false;
    }

    for (unsigned int i = 0; config_string_common[i].key; i++) {
        StringConfigData &entry = config_string_common[i];
        if (entry.changed)
            entry.value = config->write (String (entry.key), entry.value);
        entry.changed = false;
    }

    for (unsigned int j = 0; j < __key_conf_pages_num; j++) {
        for (unsigned int i = 0; __key_conf_pages[j].data[i].key; i++) {
            if (__key_conf_pages[j].data[i].changed)
                config->write (String (__key_conf_pages[j].data[i].key),
                               String (__key_conf_pages[j].data[i].value));
            __key_conf_pages[j].data[i].changed = false;
        }
    }

    for (unsigned int i = 0; config_color_common[i].fg_key; i++) {
        ColorConfigData &entry = config_color_common[i];
        if (entry.changed) {
            entry.fg_value = config->write (String (entry.fg_key),
                                            entry.fg_value);
            entry.bg_value = config->write (String (entry.bg_key),
                                            entry.bg_value);
        }
        entry.changed = false;
    }

    __config_changed = false;

    if (__style_changed) {
        scim_make_dir (user_config_dir_name ());
        __user_style_file.save (user_style_file_name ().c_str ());
        __style_changed = false;
    }

    romaji_page_save_config (config);
    kana_page_save_config (config);
}

static bool
query_changed (void)
{
    return
        __config_changed ||
        __style_changed ||
        romaji_page_query_changed () ||
        kana_page_query_changed ();
}


static void
on_default_toggle_button_toggled (GtkCheckButton  *togglebutton,
                                  gpointer         user_data)
{
    BoolConfigData *entry = static_cast<BoolConfigData*> (user_data);

    if (entry) {
        entry->value = gtk_check_button_get_active (togglebutton);
        entry->changed = true;
        __config_changed = true;
    }
}

static void
on_default_spin_button_changed (GtkSpinButton *spinbutton, gpointer user_data)
{
    IntConfigData *entry = static_cast<IntConfigData*> (user_data);

    if (entry) {
        entry->value = static_cast<int> (gtk_spin_button_get_value (spinbutton));
        entry->changed = true;
        __config_changed = true;
    }
}

static void
on_default_editable_changed (GtkEditable *editable,
                             gpointer     user_data)
{
    StringConfigData *entry = static_cast <StringConfigData*> (user_data);

    if (entry) {
        entry->value = String (gtk_editable_get_text (GTK_EDITABLE (editable)));
        entry->changed = true;
        __config_changed = true;
    }
}

static void
default_keys_selected (const gchar *keys, gpointer user_data)
{
    StringConfigData *data = static_cast <StringConfigData*> (user_data);

    if (strcmp (keys, gtk_editable_get_text (GTK_EDITABLE (data->widget))))
        gtk_editable_set_text (GTK_EDITABLE (data->widget), keys);
}

static void
on_default_key_selection_clicked (GtkButton *button,
                                  gpointer   user_data)
{
    StringConfigData *data = static_cast <StringConfigData*> (user_data);

    if (data)
        run_key_selection_dialog (
            GTK_WIDGET (button), _(data->title),
            gtk_editable_get_text (GTK_EDITABLE (data->widget)),
            default_keys_selected, data);
}

static void
on_default_combo_changed (GtkEditable *editable,
                          gpointer user_data)
{
    StringConfigData *entry = static_cast<StringConfigData*> (user_data);
    ComboConfigCandidate *data = static_cast<ComboConfigCandidate*>
        (g_object_get_data (G_OBJECT (editable),
                            DATA_POINTER_KEY));

    if (!entry) return;
    if (!data) return;

    const char *label =  gtk_editable_get_text (GTK_EDITABLE (editable));

    for (unsigned int i = 0; data[i].label; i++) {
        if (label && !strcmp (_(data[i].label), label)) {
            entry->value     = data[i].data;
            entry->changed   = true;
            __config_changed = true;
            break;
        }
    }
}

static void
on_default_option_menu_changed (GtkWidget *omenu, gpointer user_data)
{
    StringConfigData *entry = static_cast<StringConfigData*> (user_data);
    ComboConfigCandidate *data = static_cast<ComboConfigCandidate*>
        (g_object_get_data (G_OBJECT (omenu),
                            DATA_POINTER_KEY));

    if (!entry) return;
    if (!data) return;

    for (int i = 0; data[i].label; i++) {
        if (i == gtk_combo_box_get_active (GTK_COMBO_BOX (omenu))) {
            entry->value     = data[i].data;
            entry->changed   = true;
            __config_changed = true;
            break;
        }
    }
}

static void
on_preedit_style_menu_changed (GtkWidget *omenu, gpointer user_data)
{
    GtkWidget *widget = GTK_WIDGET (user_data);

    gint idx = gtk_combo_box_get_active (GTK_COMBO_BOX (omenu));

    for (int i = 0; preedit_style[i].data && i <= idx; i++) {
        if (i == idx &&
            (!strcmp (preedit_style[i].data, "Color") ||
             !strcmp (preedit_style[i].data, "FGColor") ||
             !strcmp (preedit_style[i].data, "BGColor")))
        {
            gtk_widget_set_sensitive (widget, TRUE);
            return;
        }
    }

    gtk_widget_set_sensitive (widget, FALSE);
}

static void
on_dict_menu_label_toggled (GtkCheckButton  *togglebutton,
                            gpointer         user_data)
{
    bool active = gtk_check_button_get_active (togglebutton);

    BoolConfigData *entry;
    entry = find_bool_config_entry (SCIM_ANTHY_CONFIG_SHOW_DICT_ADMIN_LABEL);
    if (entry->widget)
        gtk_widget_set_sensitive (GTK_WIDGET (entry->widget), active);
    entry = find_bool_config_entry (SCIM_ANTHY_CONFIG_SHOW_ADD_WORD_LABEL);
    if (entry->widget)
        gtk_widget_set_sensitive (GTK_WIDGET (entry->widget), active);
}

static void
on_key_category_menu_changed (GtkWidget *omenu, gpointer user_data)
{
    GtkTreeView *treeview = GTK_TREE_VIEW (user_data);
    GtkListStore *store = GTK_LIST_STORE (gtk_tree_view_get_model (treeview));

    gtk_list_store_clear (store);

    gint idx = gtk_combo_box_get_active (GTK_COMBO_BOX (omenu));

    bool use_filter = false;

    if (idx - KEY_CATEGORY_INDEX_OFFSET >= 0 &&
        idx - KEY_CATEGORY_INDEX_OFFSET < (gint) __key_conf_pages_num)
    {
        append_key_bindings (treeview, idx - KEY_CATEGORY_INDEX_OFFSET, NULL);

    } else if (idx == KEY_CATEGORY_INDEX_SEARCH_BY_KEY) {
        // search by key
        use_filter = true;
        const char *str = gtk_editable_get_text (GTK_EDITABLE (__widget_key_filter));
        for (unsigned int i = 0; i < __key_conf_pages_num; i++)
            append_key_bindings (treeview, i, str);

    } else if (idx == KEY_CATEGORY_INDEX_ALL) {
        // all
        for (unsigned int i = 0; i < __key_conf_pages_num; i++)
            append_key_bindings (treeview, i, NULL);
    }

    gtk_widget_set_sensitive (__widget_key_filter,        use_filter);
    gtk_widget_set_sensitive (__widget_key_filter_button, use_filter);
}

static void
on_key_theme_menu_changed (GtkWidget *omenu, gpointer user_data)
{
    gint idx = theme_menu_get_active (omenu);
    gint theme_idx = idx - 2; // user definad and default

    if (idx < 0)
        return; // the menu is being refilled

    // clear all key bindings
    if (idx != 0) {
        for (unsigned int j = 0; j < __key_conf_pages_num; j++) {
            for (unsigned int i = 0; __key_conf_pages[j].data[i].key; i++) {
                __key_conf_pages[j].data[i].value = "";
                __key_conf_pages[j].data[i].changed = true;
            }
        }
    }

    // set new key bindings
    if (idx == KEY_THEME_INDEX_USER_DEFINED) {
        __config_key_theme      = String ("User defined");
        __config_key_theme_file = String (""); //__user_style_file.get_file_name ();

    } else if (idx == KEY_THEME_INDEX_DEFAULT) {
        for (unsigned int j = 0; j < __key_conf_pages_num; j++) {
            for (unsigned int i = 0; __key_conf_pages[j].data[i].key; i++) {
                __key_conf_pages[j].data[i].value
                    = __key_conf_pages[j].data[i].default_value;
            }
        }
        __config_key_theme      = String ("Default");
        __config_key_theme_file = String ("");

    } else if (theme_idx >= 0) {
        // reset key bindings
        StyleLines lines;
        StyleLines::iterator it;
        __style_list[theme_idx].get_entry_list (lines, "KeyBindings");
        for (it = lines.begin (); it != lines.end (); it++) {
            if (it->get_type () != SCIM_ANTHY_STYLE_LINE_KEY)
                continue;
            String key, fullkey;
            it->get_key (key);
            fullkey = String ("/IMEngine/Anthy/") + key;
            StringConfigData *entry = find_key_config_entry (fullkey.c_str ());
            if (entry) {
                it->get_value (entry->value);
                entry->changed = true;
            } else {
                std::cerr << "No entry for : " << key << std::endl;
            }
        }
        __config_key_theme      = __style_list[theme_idx].get_title ();
        __config_key_theme_file = __style_list[theme_idx].get_file_name ();
    }

    // sync widgets
    if (idx != KEY_THEME_INDEX_USER_DEFINED) {
        gtk_combo_box_set_active
            (GTK_COMBO_BOX (__widget_key_categories_menu),
             KEY_CATEGORY_INDEX_ALL);
        gtk_widget_set_sensitive (__widget_key_filter, FALSE);
        gtk_widget_set_sensitive (__widget_key_filter_button, FALSE);
        GtkTreeModel *model;
        model = gtk_tree_view_get_model (
            GTK_TREE_VIEW (__widget_key_list_view));
        gtk_list_store_clear (GTK_LIST_STORE (model));
#if 0
        append_key_bindings (GTK_TREE_VIEW (__widget_key_list_view),
                             KEY_CATEGORY_INDEX_ALL, NULL);
#else
        for (unsigned int i = 0; i < __key_conf_pages_num; i++)
            append_key_bindings (GTK_TREE_VIEW (__widget_key_list_view),
                                 i, NULL);
#endif
    }

    __config_changed = true;
}

static void
key_filter_selected (const gchar *keys, gpointer user_data)
{
    GtkEditable *entry = GTK_EDITABLE (user_data);

    if (strcmp (keys, gtk_editable_get_text (entry)))
        gtk_editable_set_text (entry, keys);

    GtkTreeModel *model;
    model = gtk_tree_view_get_model (
        GTK_TREE_VIEW (__widget_key_list_view));
    gtk_list_store_clear (GTK_LIST_STORE (model));
    for (unsigned int i = 0; i < __key_conf_pages_num; i++)
        append_key_bindings (GTK_TREE_VIEW (__widget_key_list_view),
                             i, keys);
}

static void
on_key_filter_selection_clicked (GtkButton *button,
                                 gpointer   user_data)
{
    GtkWidget *entry = GTK_WIDGET (user_data);

    if (entry)
        run_key_selection_dialog (
            GTK_WIDGET (button), _("Set key filter"),
            gtk_editable_get_text (GTK_EDITABLE (entry)),
            key_filter_selected, entry);
}

static void
on_key_list_view_row_activated (GtkTreeView       *treeview,
                                GtkTreePath       *path,
                                GtkTreeViewColumn *column,
                                gpointer           user_data)
{
    key_list_view_popup_key_selection (treeview);
}

static void
on_key_list_selection_changed (GtkTreeSelection *selection, gpointer data)
{
    GtkTreeModel *model = NULL;
    GtkTreeIter iter;

    gboolean selected;

    selected = gtk_tree_selection_get_selected (selection, &model, &iter);

    if (__widget_choose_keys_button) {
        if (selected) {
            gtk_widget_set_sensitive (__widget_choose_keys_button, true);
        } else {
            gtk_widget_set_sensitive (__widget_choose_keys_button, false);
        }
    }
}

static void
on_choose_keys_button_clicked (GtkWidget *button, gpointer data)
{
    GtkTreeView *treeview = GTK_TREE_VIEW (data);
    key_list_view_popup_key_selection (treeview);
}

static void
on_dict_launch_button_clicked (GtkButton *button, gpointer user_data)
{
    StringConfigData *entry = static_cast <StringConfigData*> (user_data);

    if (entry->widget) {
        const char *command = gtk_editable_get_text (GTK_EDITABLE (entry->widget));
        if (command && *command)
            util_launch_program (command);
    }
}

static void
on_use_custom_lookup_window_toggled (GtkCheckButton *toggle_button,
                                     gpointer user_data)
{
    GtkWidget *widget = GTK_WIDGET (user_data);
    gboolean active = gtk_check_button_get_active (toggle_button);
    gtk_widget_set_sensitive (widget, active);
}

static void
on_color_button_changed (ScimAnthyColorButton *button,
                         gpointer              user_data)
{
    ColorConfigData *entry = static_cast <ColorConfigData*> (user_data);

    if (entry->widget) {
        scim_anthy_color_button_get_colors (button, &entry->fg_value, &entry->bg_value);
        entry->changed = true;
        __config_changed = true;
    }
}

}
/*
vi:ts=4:nowrap:ai:expandtab
*/
