/* -*- Mode: C; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */
/*
 *  Copyright (C) 2005 Takuro Ashie <ashie@homa.ne.jp>
 *  Copyright (C) 2006 Takashi Nakamoto <bluedwarf@bpost.plala.or.jp>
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

#pragma once

#define Uses_SCIM_CONFIG_BASE
#include <scim_trans_commands.h>
#include <scim_helper.h>
#include <gtk/gtk.h>
#include <map>
#include <vector>
#include "scim_anthy_const.h"

using namespace scim;
using std::map;

struct _scim_anthy_input_context
{
    const HelperAgent *agent;
    int          ic;
    String       ic_uuid;
};
typedef struct _scim_anthy_input_context InputContext;

class AnthyHelper
{
public:
    AnthyHelper ();
    virtual ~AnthyHelper ();

    void attach_input_context   (InputContext input_context);
    InputContext get_input_context ();
    void init                   (const ConfigPointer &config);
    void reload_config          (void);

    // Whether the windows can be placed at the caret. GTK4 cannot place a
    // toplevel itself; this helper does it through Xlib, so only on X11.
    bool can_place_windows      (void) const;

    void show_aux_string        (void);
    void show_lookup_table      (void);
    void hide_aux_string        (void);
    void hide_lookup_table      (void);
    void update_aux_string      (const WideString &str,
                                 const AttributeList &attrs
                                 = AttributeList());
    void update_lookup_table    (const LookupTable &table);

    void show_note              (void);
    void hide_note              (void);
    void update_note            (const WideString &str);

    void update_spot_location   (int x, int y);
    void updated_screen         (int screen_num);

private:
    bool m_initialized;

    /* input context */
    InputContext  m_input_context;

    /* config */
    ConfigPointer m_config;

    GdkDisplay *m_display;

    int spot_location_x;
    int spot_location_y;

    map< String, GdkRGBA > m_colors;
    map< String, String > m_default_colors;

    map< String, String > m_fonts;
    map< String, String > m_default_fonts;

    GtkCssProvider *m_css_provider;

    /* helper main window */
    GtkWidget *m_helper_window;
    GtkWidget *m_helper_vbox;
    int m_helper_window_x;
    int m_helper_window_y;

    /* aux string */
    bool m_aux_string_visible;
    GtkWidget *m_aux_string_label;

    /* lookup table and candidates */
    int m_current_lookup_table_page_size;
    bool m_lookup_table_visible;
    GtkWidget *m_lookup_table_vbox;
    std::vector<GtkWidget *> m_candidates;

    /* note window */
    bool m_note_visible;
    GtkWidget *m_note_window;
    GtkWidget *m_note_label;

private:
    GdkRGBA get_color_from_key     (const String &key);
    String  get_font_from_key      (const String &key);

    GtkWidget *create_popup_window (const char *css_class);
    void move_window               (GtkWidget *window, int x, int y);
    void get_screen_size           (int &width, int &height);
    void get_widget_size           (GtkWidget *widget, int &width, int &height);

    void allocate_candidates_label (int size);

    void move_helper_window_to_spot_location (void);
    void rearrange_helper_window    (void);
    void rearrange_note_window      (void);
    void update_style               (void);
};
