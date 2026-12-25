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

#pragma once

#ifdef HAVE_CONFIG_H
  #include <config.h>
#endif

#include <gtk/gtk.h>
#include <gdk/gdkkeysyms.h>

#define SCIM_ANTHY_USE_GTK
#include <scim.h>
#include "scim_anthy_style_file.h"

namespace scim_anthy {

GtkWidget *create_subgroup_label    (const char *text,
                                     GtkWidget  *table,
                                     gint        idx);
GtkWidget *create_check_button      (const char *config_key,
                                     GtkWidget  *table,
                                     int         idx);
GtkWidget *create_spin_button       (const char *config_key,
                                     GtkWidget  *table,
                                     int         idx);
GtkWidget *create_entry             (const char *config_key,
                                     GtkWidget  *table,
                                     int         idx);
GtkWidget *create_combo             (const char *config_key,
                                     gpointer    candidates_p,
                                     GtkWidget  *table,
                                     gint        idx);
GtkWidget *create_option_menu       (const char *config_key,
                                     gpointer    candidates_p,
                                     GtkWidget  *table,
                                     gint        idx);
GtkWidget *create_color_button      (const char *config_key);
GtkWidget *create_key_select_button (const char *config_key,
                                     GtkWidget  *table,
                                     int         idx);
void       set_left_padding         (GtkWidget  *widget,
                                     gint        padding);

// Theme/layout menus list only the style files that have the relevant
// section, so each row stores its index (0: user defined, 1: default,
// 2 + n: __style_list[n]) as its id instead of relying on its position.
void       theme_menu_append        (GtkWidget  *combo,
                                     gint        idx,
                                     const char *label);
void       theme_menu_set_active    (GtkWidget  *combo,
                                     gint        idx);
gint       theme_menu_get_active    (GtkWidget  *combo);

extern StyleFiles __style_list;
extern StyleFile  __user_style_file;
extern bool       __config_changed;
extern bool       __style_changed;

};
