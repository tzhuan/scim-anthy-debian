/* 
 * Copyright (C) 2005 Hiroyuki Ikezoe <poincare@ikezoe.net>
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301 USA.
 */
/*
 * The original code is gimpfgbgeditor.h in GIMP-2.3.2.
 * Copyright (C) 2004 Michael Natterer <mitch@gimp.org>
 */

#pragma once

#include <gtk/gtk.h>
#include <scim.h>

using namespace scim;

#define SCIM_ANTHY_TYPE_COLOR_BUTTON            (scim_anthy_color_button_get_type ())
#define SCIM_ANTHY_COLOR_BUTTON(obj)            (G_TYPE_CHECK_INSTANCE_CAST ((obj), SCIM_ANTHY_TYPE_COLOR_BUTTON, ScimAnthyColorButton))
#define SCIM_ANTHY_IS_COLOR_BUTTON(obj)         (G_TYPE_CHECK_INSTANCE_TYPE ((obj), SCIM_ANTHY_TYPE_COLOR_BUTTON))

typedef struct _ScimAnthyColorButton      ScimAnthyColorButton;
typedef struct _ScimAnthyColorButtonClass ScimAnthyColorButtonClass;

struct _ScimAnthyColorButton
{
    GtkDrawingArea   parent_instance;

    cairo_surface_t *swap_icon;
    gint             rect_width;
    gint             rect_height;
    GdkRGBA          fg_color;
    GdkRGBA          bg_color;
};

struct _ScimAnthyColorButtonClass
{
    GtkDrawingAreaClass parent_class;

    /*  signals  */
    void (* color_changed) (ScimAnthyColorButton *button);
};

GType       scim_anthy_color_button_get_type    (void) G_GNUC_CONST;
GtkWidget * scim_anthy_color_button_new         (void);
gboolean    scim_anthy_color_button_get_colors  (ScimAnthyColorButton *button,
                                           String *fg_value,
                                           String *bg_value);
gboolean    scim_anthy_color_button_set_colors  (ScimAnthyColorButton *button,
                                           const String &fg_value,
                                           const String &bg_value);
