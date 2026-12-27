/* -*- Mode: C++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */
/*
 *  Copyright (C) 2005 Takuro Ashie
 *  Copyright (C) 2006 - 2007 Takashi Nakamoto <bluedwarf@bpost.plala.or.jp>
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

#define Uses_SCIM_HELPER
#define Uses_SCIM_CONFIG_BASE

#ifdef HAVE_CONFIG_H
  #include <config.h>
#endif

#include <map>
#include <scim.h>
#include <gtk/gtk.h>
#ifdef SCIM_ANTHY_HAVE_X11
#include <gdk/x11/gdkx.h>
#include <X11/Xlib.h>
#endif
#include "scim_anthy_intl.h"
#include "scim_anthy_helper.h"
#include "scim_anthy_const.h"
#include "scim_anthy_prefs.h"

using namespace scim;

#define scim_module_init anthy_imengine_helper_LTX_scim_module_init
#define scim_module_exit anthy_imengine_helper_LTX_scim_module_exit
#define scim_helper_module_number_of_helpers anthy_imengine_helper_LTX_scim_helper_module_number_of_helpers
#define scim_helper_module_get_helper_info anthy_imengine_helper_LTX_scim_helper_module_get_helper_info
#define scim_helper_module_run_helper anthy_imengine_helper_LTX_scim_helper_module_run_helper

static gboolean   helper_agent_input_handler  (GIOChannel          *source,
                                               GIOCondition         condition,
                                               gpointer             user_data);
static void       slot_update_spot_location   (const HelperAgent   *agent,
                                               int                  ic,
                                               const String        &uuid,
                                               int                  x,
                                               int                  y);
static void       slot_imengine_event         (const HelperAgent   *agent,
                                               int                  ic,
                                               const String        &uuid,
                                               const Transaction   &trans);
static void       slot_attach_input_context   (const HelperAgent   *agent,
                                               int                  ic,
                                               const String        &ic_uuid);
static gboolean   timeout_func                (gpointer             data);
static void       timeout_ctx_destroy_func    (gpointer             data);

static void       run                         (const String        &display,
                                               const ConfigPointer &config);

HelperAgent  helper_agent;
AnthyHelper *helper = NULL;

// GTK4 has no gtk_main ()/gtk_main_quit (); the helper drives its own loop.
static GMainLoop *main_loop = NULL;

HelperInfo helper_info (SCIM_ANTHY_HELPER_UUID,        // uuid
                        "",                            // name
                        "",                            // icon
                        "",
                        SCIM_HELPER_NEED_SCREEN_INFO |
                        SCIM_HELPER_NEED_SPOT_LOCATION_INFO);

class TimeoutContext {
public:
    TimeoutContext (int ic, const String &uuid, uint32 id)
        : m_ic   (ic),
          m_uuid (uuid),
          m_id   (id)
        {}
    virtual ~TimeoutContext () {}
public:
    int    m_ic;
    String m_uuid;
    uint32 m_id;
};
typedef std::map <uint32, guint> TimeoutIDList;
std::map <int, TimeoutIDList> timeout_ids;


//Module Interface
extern "C" {
    void scim_module_init (void)
    {
        bindtextdomain (GETTEXT_PACKAGE, SCIM_ANTHY_LOCALEDIR);
        bind_textdomain_codeset (GETTEXT_PACKAGE, "UTF-8");

        helper_info.name = String (_("Anthy helper"));
        helper_info.description = String (
            _("A helper module for Anthy IMEngine."));
    }

    void scim_module_exit (void)
    {
    }

    unsigned int scim_helper_module_number_of_helpers (void)
    {
        return 1;
    }

    bool scim_helper_module_get_helper_info (unsigned int idx, HelperInfo &info)
    {
        if (idx == 0) {
            info = helper_info; 
            return true;
        }
        return false;
    }

    void scim_helper_module_run_helper (const String &uuid,
                                        const ConfigPointer &config,
                                        const String &display)
    {
        SCIM_DEBUG_MAIN(1) << "anthy_imengine_helper_LTX_scim_helper_module_run_helper ()\n";

        if (uuid == String (SCIM_ANTHY_HELPER_UUID)) {
            run (display, config);
        }

        SCIM_DEBUG_MAIN(1) << "exit anthy_imengine_helper_LTX_scim_helper_module_run_helper ()\n";
    }
}

static void
quit_main_loop (void)
{
    if (main_loop)
        g_main_loop_quit (main_loop);
}

static gboolean
helper_agent_input_handler (GIOChannel *source,
                            GIOCondition condition,
                            gpointer user_data)
{
    if (condition == G_IO_IN) {
        HelperAgent *agent = static_cast<HelperAgent*> (user_data);
        if (agent && agent->has_pending_event ())
            agent->filter_event ();
    } else if (condition == G_IO_ERR || condition == G_IO_HUP) {
        quit_main_loop ();
    }
    return TRUE;
}

static void
slot_exit (const HelperAgent *agent, int ic, const String &uuid)
{
    quit_main_loop ();
}

static void
slot_update_spot_location   (const HelperAgent *agent,
                             int ic, const String &uuid,
                             int x, int y)
{
    helper->update_spot_location (x,y);
}

// The primary selection is only available asynchronously in GTK4, so the
// reply to SCIM_ANTHY_TRANS_CMD_GET_SELECTION is sent from this callback.
struct AnthySelectionRequest
{
    int    ic;
    String uuid;
};

static void
selection_read_cb (GObject *source, GAsyncResult *result, gpointer user_data)
{
    AnthySelectionRequest *req = static_cast<AnthySelectionRequest *> (user_data);
    WideString selection;

    gchar *text = gdk_clipboard_read_text_finish (GDK_CLIPBOARD (source),
                                                  result, NULL);
    if (text) {
        selection = utf8_mbstowcs (text);
        g_free (text);
    }

    Transaction send;
    send.put_command (SCIM_ANTHY_TRANS_CMD_GET_SELECTION);
    send.put_data (selection);
    helper_agent.send_imengine_event (req->ic, req->uuid, send);

    delete req;
}

static void
slot_imengine_event (const HelperAgent *agent, int ic,
                     const String &uuid, const Transaction &recv)
{
    TransactionReader reader (recv);
    int cmd;

    if (!reader.get_command (cmd))
        return;

    switch (cmd) {
    case SCIM_ANTHY_TRANS_CMD_GET_SELECTION:
    {
        GdkDisplay *display = gdk_display_get_default ();
        GdkClipboard *primary = display
            ? gdk_display_get_primary_clipboard (display) : NULL;

        if (primary) {
            AnthySelectionRequest *req = new AnthySelectionRequest;
            req->ic   = ic;
            req->uuid = uuid;
            gdk_clipboard_read_text_async (primary, NULL,
                                           selection_read_cb, req);
        } else {
            Transaction send;
            send.put_command (SCIM_ANTHY_TRANS_CMD_GET_SELECTION);
            send.put_data (WideString ());
            helper_agent.send_imengine_event (ic, uuid, send);
        }
        break;
    }
    case SCIM_ANTHY_TRANS_CMD_TIMEOUT_ADD:
    {
        uint32 id, time_msec;
        if (!reader.get_data (id) || !reader.get_data (time_msec))
            break;
        TimeoutContext *ctx = new TimeoutContext (ic, uuid, id);
        guint timeout_id = g_timeout_add_full (G_PRIORITY_DEFAULT,
                                               time_msec,
                                               timeout_func,
                                               (gpointer) ctx,
                                               timeout_ctx_destroy_func);
        timeout_ids[ic][id] = timeout_id;
        break;
    }
    case SCIM_ANTHY_TRANS_CMD_TIMEOUT_REMOVE:
    {
        uint32 id;
        if (reader.get_data (id) &&
            timeout_ids.find (ic) != timeout_ids.end () &&
            timeout_ids[ic].find (id) != timeout_ids[ic].end ())
        {
            guint tid = timeout_ids[ic][id];
            g_source_remove (tid);
        }
        break;
    }
    case SCIM_TRANS_CMD_SHOW_AUX_STRING:
    {
        helper->show_aux_string ();
        break;
    }
    case SCIM_TRANS_CMD_SHOW_LOOKUP_TABLE:
    {
        helper->show_lookup_table ();
        break;
    }
    case SCIM_TRANS_CMD_HIDE_AUX_STRING:
    {
        helper->hide_aux_string ();
        break;
    }
    case SCIM_TRANS_CMD_HIDE_LOOKUP_TABLE:
    {
        helper->hide_lookup_table ();
        break;
    }
    case SCIM_TRANS_CMD_UPDATE_AUX_STRING:
    {
        WideString str;
        AttributeList attr;
        reader.get_data (str);
        reader.get_data (attr);
        helper->update_aux_string (str, attr);
        break;
    }
    case SCIM_TRANS_CMD_UPDATE_LOOKUP_TABLE:
    {
        CommonLookupTable table;
        reader.get_data (table);
        helper->update_lookup_table (table);
        break;
    }
    case SCIM_ANTHY_TRANS_CMD_SHOW_NOTE:
    {
        helper->show_note ();
        break;
    }
    case SCIM_ANTHY_TRANS_CMD_HIDE_NOTE:
    {
        helper->hide_note ();
        break;
    }
    case SCIM_ANTHY_TRANS_CMD_UPDATE_NOTE:
    {
        WideString str;
        reader.get_data (str);
        helper->update_note (str);
        break;
    }
    default:
        // The tray icon commands are ignored: GTK4 has no tray icon, and
        // the SCIM panel already shows the input mode and the menu.
        break;
    }
}

static void
slot_update_screen (const HelperAgent *agent, int ic,
                    const String &ic_uuid, int screen_number)
{
    helper->updated_screen (screen_number);
}

static void
slot_reload_config (const HelperAgent *agent, int ic, const String &ic_uuid)
{
    helper->reload_config ();
}

static void
slot_attach_input_context   (const HelperAgent   *agent,
                             int                  ic,
                             const String        &ic_uuid)
{
    InputContext input_context;
    input_context.agent = agent;
    input_context.ic = ic;
    input_context.ic_uuid = ic_uuid;
    helper->attach_input_context (input_context);

    // Tell the engine whether the custom lookup window can be used. Where it
    // cannot be placed at the caret the engine uses the panel instead.
    Transaction send;
    send.put_command (SCIM_ANTHY_TRANS_CMD_ATTACHMENT_SUCCESS);
    send.put_data ((uint32) (helper->can_place_windows () ? 1 : 0));
    helper_agent.send_imengine_event (ic, ic_uuid, send);
}

static gboolean
timeout_func (gpointer data)
{
    TimeoutContext *ctx = static_cast<TimeoutContext*> (data);

    Transaction send;
    send.put_command (SCIM_ANTHY_TRANS_CMD_TIMEOUT_NOTIFY);
    send.put_data (ctx->m_id);
    helper_agent.send_imengine_event (ctx->m_ic, ctx->m_uuid, send);

    return G_SOURCE_REMOVE;
}

static void
timeout_ctx_destroy_func (gpointer data)
{
    TimeoutContext *ctx = static_cast<TimeoutContext*> (data);
    int ic = ctx->m_ic;
    uint32 id = ctx->m_id;

    if (timeout_ids.find (ic) != timeout_ids.end () &&
        timeout_ids[ic].find (id) != timeout_ids[ic].end ())
    {
        timeout_ids[ic].erase (id);
    }
    delete ctx;
}

static void
run (const String &display, const ConfigPointer &config)
{
    if (!display.empty ())
        setenv ("DISPLAY", display.c_str (), 1);

    if (!gtk_init_check ())
        return;

    main_loop = g_main_loop_new (NULL, FALSE);

    helper = new AnthyHelper;
    helper->init (config);

    helper_agent.signal_connect_exit (slot (slot_exit));
    helper_agent.signal_connect_update_spot_location (slot (slot_update_spot_location));
    helper_agent.signal_connect_process_imengine_event (slot (slot_imengine_event));
    helper_agent.signal_connect_update_screen(slot (slot_update_screen));
    helper_agent.signal_connect_reload_config(slot (slot_reload_config));
    helper_agent.signal_connect_attach_input_context(slot (slot_attach_input_context));

    // open connection
    int fd = helper_agent.open_connection (helper_info);
    GIOChannel *ch = fd >= 0 ? g_io_channel_unix_new (fd) : NULL;

    if (ch) {
        g_io_add_watch (ch, G_IO_IN,
                        helper_agent_input_handler,
                        (gpointer) &helper_agent);
        g_io_add_watch (ch, G_IO_ERR,
                        helper_agent_input_handler,
                        (gpointer) &helper_agent);
        g_io_add_watch (ch, G_IO_HUP,
                        helper_agent_input_handler,
                        (gpointer) &helper_agent);

        g_main_loop_run (main_loop);

        g_io_channel_unref (ch);
    }

    // close connection
    helper_agent.close_connection ();

    delete helper;
    helper = NULL;

    g_main_loop_unref (main_loop);
    main_loop = NULL;
}

#define ACTIVE_BG_COLOR     "/Panel/Gtk/Color/ActiveBackground"
#define ACTIVE_TEXT_COLOR   "/Panel/Gtk/Color/ActiveText"
#define NORMAL_BG_COLOR     "/Panel/Gtk/Color/NormalBackground"
#define NORMAL_TEXT_COLOR   "/Panel/Gtk/Color/NormalText"

#define LOOKUP_FONT         "/Panel/Gtk/Font"

AnthyHelper::AnthyHelper ()
    : m_initialized               (false),
      m_config                    (NULL),
      m_display                   (NULL),
      spot_location_x             (0),
      spot_location_y             (0),
      m_css_provider              (NULL),
      m_helper_window             (NULL),
      m_helper_vbox               (NULL),
      m_helper_window_x           (0),
      m_helper_window_y           (0),
      m_aux_string_visible        (false),
      m_aux_string_label          (NULL),
      m_current_lookup_table_page_size (0),
      m_lookup_table_visible      (false),
      m_lookup_table_vbox         (NULL),
      m_note_visible              (false),
      m_note_window               (NULL),
      m_note_label                (NULL)
{
// input context
    m_input_context.agent   = NULL;
    m_input_context.ic      = 0;
    m_input_context.ic_uuid = String ();

// default colors
#define REGISTER_DEFAULT_COLOR( key, color ) \
    m_default_colors.insert (make_pair (String (key), String(color)));

    REGISTER_DEFAULT_COLOR(ACTIVE_BG_COLOR, "light sky blue");
    REGISTER_DEFAULT_COLOR(ACTIVE_TEXT_COLOR, "black");
    REGISTER_DEFAULT_COLOR(NORMAL_BG_COLOR, "white");
    REGISTER_DEFAULT_COLOR(NORMAL_TEXT_COLOR, "black");
    REGISTER_DEFAULT_COLOR(SCIM_ANTHY_CONFIG_LOOKUP_BORDER_COLOR,
                           SCIM_ANTHY_CONFIG_LOOKUP_BORDER_COLOR_DEFAULT);
    REGISTER_DEFAULT_COLOR(SCIM_ANTHY_CONFIG_NOTE_BORDER_COLOR,
                           SCIM_ANTHY_CONFIG_NOTE_BORDER_COLOR_DEFAULT);
    REGISTER_DEFAULT_COLOR(SCIM_ANTHY_CONFIG_NOTE_BG_COLOR,
                           SCIM_ANTHY_CONFIG_NOTE_BG_COLOR_DEFAULT);
    REGISTER_DEFAULT_COLOR(SCIM_ANTHY_CONFIG_NOTE_TEXT_COLOR,
                           SCIM_ANTHY_CONFIG_NOTE_TEXT_COLOR_DEFAULT);
    REGISTER_DEFAULT_COLOR(SCIM_ANTHY_CONFIG_AUX_TEXT_COLOR,
                           SCIM_ANTHY_CONFIG_AUX_TEXT_COLOR_DEFAULT);
    REGISTER_DEFAULT_COLOR(SCIM_ANTHY_CONFIG_AUX_BG_COLOR,
                           SCIM_ANTHY_CONFIG_AUX_BG_COLOR_DEFAULT);

#define REGISTER_DEFAULT_FONT( key, font )\
    m_default_fonts.insert (make_pair (String (key), String(font)));

    REGISTER_DEFAULT_FONT(LOOKUP_FONT, "Sans 12");
    REGISTER_DEFAULT_FONT(SCIM_ANTHY_CONFIG_NOTE_FONT,
                          SCIM_ANTHY_CONFIG_NOTE_FONT_DEFAULT);
}

AnthyHelper::~AnthyHelper ()
{
    if (m_display && m_css_provider)
        gtk_style_context_remove_provider_for_display (
            m_display, GTK_STYLE_PROVIDER (m_css_provider));
    if (m_css_provider)
        g_object_unref (m_css_provider);

    // The windows own their children.
    if (m_helper_window)
        gtk_window_destroy (GTK_WINDOW (m_helper_window));
    if (m_note_window)
        gtk_window_destroy (GTK_WINDOW (m_note_window));
}

void
AnthyHelper::attach_input_context (InputContext input_context)
{
    m_input_context.agent   = input_context.agent;
    m_input_context.ic      = input_context.ic;
    m_input_context.ic_uuid = input_context.ic_uuid;
}

InputContext
AnthyHelper::get_input_context ()
{
    return m_input_context;
}

bool
AnthyHelper::can_place_windows (void) const
{
#ifdef SCIM_ANTHY_HAVE_X11
    return m_display && GDK_IS_X11_DISPLAY (m_display);
#else
    return false;
#endif
}

GtkWidget *
AnthyHelper::create_popup_window (const char *css_class)
{
    GtkWidget *window = gtk_window_new ();

    gtk_window_set_decorated (GTK_WINDOW (window), FALSE);
    gtk_window_set_resizable (GTK_WINDOW (window), FALSE);
    gtk_widget_add_css_class (window, css_class);

#ifdef SCIM_ANTHY_HAVE_X11
    // GTK4 dropped GTK_WINDOW_POPUP. Make the window override-redirect, so
    // the window manager neither decorates it nor gives it the focus, and
    // it can be placed at the caret. This must happen before it is mapped.
    if (GDK_IS_X11_DISPLAY (gtk_widget_get_display (window))) {
        gtk_widget_realize (window);
        GdkSurface *s = gtk_native_get_surface (GTK_NATIVE (window));
        if (s && GDK_IS_X11_SURFACE (s)) {
            G_GNUC_BEGIN_IGNORE_DEPRECATIONS
            XSetWindowAttributes attrs;
            attrs.override_redirect = True;
            XChangeWindowAttributes (GDK_SURFACE_XDISPLAY (s),
                                     gdk_x11_surface_get_xid (s),
                                     CWOverrideRedirect, &attrs);
            G_GNUC_END_IGNORE_DEPRECATIONS
        }
    }
#endif

    return window;
}

void
AnthyHelper::move_window (GtkWidget *window, int x, int y)
{
#ifdef SCIM_ANTHY_HAVE_X11
    // GTK4 removed gtk_window_move (); placing a window is an X11-only
    // ability, so the Xlib call is the point here.
    GdkSurface *s = gtk_native_get_surface (GTK_NATIVE (window));
    if (s && GDK_IS_X11_SURFACE (s)) {
        G_GNUC_BEGIN_IGNORE_DEPRECATIONS
        XMoveWindow (GDK_SURFACE_XDISPLAY (s),
                     gdk_x11_surface_get_xid (s), x, y);
        XFlush (GDK_SURFACE_XDISPLAY (s));
        G_GNUC_END_IGNORE_DEPRECATIONS
    }
#else
    (void) window; (void) x; (void) y;
#endif
}

void
AnthyHelper::get_screen_size (int &width, int &height)
{
    width = height = G_MAXINT;

    if (!m_display)
        return;

    // The monitor under the caret, or the first one.
    GListModel *monitors = gdk_display_get_monitors (m_display);
    guint n = g_list_model_get_n_items (monitors);
    for (guint i = 0; i < n; i++) {
        GdkMonitor *monitor = GDK_MONITOR (g_list_model_get_item (monitors, i));
        GdkRectangle geom;
        gdk_monitor_get_geometry (monitor, &geom);
        g_object_unref (monitor);

        bool contains = spot_location_x >= geom.x &&
                        spot_location_x <  geom.x + geom.width &&
                        spot_location_y >= geom.y &&
                        spot_location_y <  geom.y + geom.height;
        if (i == 0 || contains) {
            width  = geom.x + geom.width;
            height = geom.y + geom.height;
        }
        if (contains)
            break;
    }
}

void
AnthyHelper::get_widget_size (GtkWidget *widget, int &width, int &height)
{
    GtkRequisition req;
    gtk_widget_get_preferred_size (widget, NULL, &req);
    width  = req.width;
    height = req.height;
}

void
AnthyHelper::init (const ConfigPointer &config)
{
    m_config = config;

    m_display = gdk_display_get_default ();
    if (m_display == NULL)
        return;

    m_css_provider = gtk_css_provider_new ();
    gtk_style_context_add_provider_for_display (
        m_display, GTK_STYLE_PROVIDER (m_css_provider),
        GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);

    // helper window
    m_helper_window = create_popup_window ("anthy-helper");
    gtk_window_set_default_size (GTK_WINDOW (m_helper_window), 100, 20);

    m_helper_vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 0);
    gtk_window_set_child (GTK_WINDOW (m_helper_window), m_helper_vbox);

    // lookup table
    m_lookup_table_visible = false;
    m_lookup_table_vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 0);
    gtk_box_set_homogeneous (GTK_BOX (m_lookup_table_vbox), TRUE);
    gtk_widget_set_visible (m_lookup_table_vbox, FALSE);
    gtk_box_append (GTK_BOX (m_helper_vbox), m_lookup_table_vbox);

    // aux string, below the candidates
    m_aux_string_visible = false;
    m_aux_string_label = gtk_label_new ("");
    gtk_label_set_xalign (GTK_LABEL (m_aux_string_label), 0.0);
    gtk_widget_add_css_class (m_aux_string_label, "anthy-aux");
    gtk_widget_set_visible (m_aux_string_label, FALSE);
    gtk_box_append (GTK_BOX (m_helper_vbox), m_aux_string_label);

    // note window
    m_note_visible = false;
    m_note_window = create_popup_window ("anthy-note");
    gtk_window_set_default_size (GTK_WINDOW (m_note_window), 100, 20);

    m_note_label = gtk_label_new ("");
    gtk_widget_add_css_class (m_note_label, "anthy-note-label");
    gtk_window_set_child (GTK_WINDOW (m_note_window), m_note_label);

    m_initialized = true;

    reload_config ();
}

static void
parse_color (const String &str, GdkRGBA &color)
{
    // pango_color_parse () knows the X11 names, spaces included
    // ("light sky blue"), which is what older configs contain.
    PangoColor pc;
    if (pango_color_parse (&pc, str.c_str ())) {
        color.red   = pc.red   / 65535.0f;
        color.green = pc.green / 65535.0f;
        color.blue  = pc.blue  / 65535.0f;
        color.alpha = 1.0f;
        return;
    }
    if (!gdk_rgba_parse (&color, str.c_str ()))
        color.red = color.green = color.blue = 0, color.alpha = 1.0f;
}

void
AnthyHelper::reload_config ()
{
    if (m_config.null ())
        return;

    // colors
    m_colors.clear ();
    for (map< String, String >::iterator p = m_default_colors.begin ();
         p != m_default_colors.end (); ++p)
    {
        String str = m_config->read (p->first, p->second);
        PangoColor pc;
        GdkRGBA color;
        // Fall back to the default if the user's color does not parse.
        if (!pango_color_parse (&pc, str.c_str ()) &&
            !gdk_rgba_parse (&color, str.c_str ()))
            str = p->second;
        parse_color (str, color);
        m_colors.insert (make_pair (p->first, color));
    }

    // fonts
    m_fonts.clear ();
    for (map< String, String >::iterator p = m_default_fonts.begin ();
         p != m_default_fonts.end (); ++p)
    {
        m_fonts.insert (make_pair (p->first,
                                   m_config->read (p->first, p->second)));
    }

    update_style ();
}

String
AnthyHelper::get_font_from_key (const String &key)
{
    map< String, String >::iterator p = m_fonts.find (key);
    return p == m_fonts.end () ? String () : p->second;
}

GdkRGBA
AnthyHelper::get_color_from_key (const String &key)
{
    map< String, GdkRGBA >::iterator p = m_colors.find (key);
    if (p == m_colors.end ())
    {
        GdkRGBA ret = { 0, 0, 0, 1 };
        return ret;
    }

    return p->second;
}

void
AnthyHelper::show_aux_string (void)
{
    if (!m_initialized ||
        m_aux_string_visible)
        return;

    m_aux_string_visible = true;

    // temporarily move the helper window to the current spot location
    if (!m_lookup_table_visible)
        move_helper_window_to_spot_location ();

    // show the helper window and the aux string
    gtk_widget_set_visible (m_aux_string_label, TRUE);
    gtk_widget_set_visible (m_helper_window, TRUE);

    rearrange_helper_window ();
}

void
AnthyHelper::show_lookup_table (void)
{
    if (!m_initialized ||
        m_lookup_table_visible)
        return;

    m_lookup_table_visible = true;

    // temporarily move the helper window to the current spot location
    if (!m_aux_string_visible)
        move_helper_window_to_spot_location ();

    gtk_widget_set_visible (m_lookup_table_vbox, TRUE);
    gtk_widget_set_visible (m_helper_window, TRUE);

    rearrange_helper_window ();
}

void
AnthyHelper::hide_aux_string (void)
{
    if (!m_initialized ||
        !m_aux_string_visible)
        return;

    m_aux_string_visible = false;

    gtk_widget_set_visible (m_aux_string_label, FALSE);

    if (m_lookup_table_visible)
    {
        move_helper_window_to_spot_location ();
        rearrange_helper_window ();
    }
    else
    {
        gtk_widget_set_visible (m_helper_window, FALSE);
    }
}

void
AnthyHelper::hide_lookup_table (void)
{
    if (!m_initialized ||
        !m_lookup_table_visible)
        return;

    m_lookup_table_visible = false;

    gtk_widget_set_visible (m_lookup_table_vbox, FALSE);

    if (m_aux_string_visible)
    {
        move_helper_window_to_spot_location ();
        rearrange_helper_window ();
    }
    else
    {
        gtk_widget_set_visible (m_helper_window, FALSE);
    }
}

void
AnthyHelper::update_aux_string (const WideString &str,
                                const AttributeList &attrs)
{
    if (!m_initialized)
        return;

    gtk_label_set_text (GTK_LABEL (m_aux_string_label),
                        utf8_wcstombs(str).c_str());

    if (m_aux_string_visible)
        rearrange_helper_window ();
    // ToDo: handle attrs
}

void
AnthyHelper::update_lookup_table (const LookupTable &table)
{
    if (!m_initialized)
        return;

    m_current_lookup_table_page_size = table.get_current_page_size ();
    allocate_candidates_label (m_current_lookup_table_page_size);

    for (int i = 0; i < (int) m_candidates.size (); i++)
    {
        GtkWidget *label = m_candidates[i];

        if (i >= m_current_lookup_table_page_size) {
            gtk_widget_set_visible (label, FALSE);
            continue;
        }

        String tmp_str = utf8_wcstombs (table.get_candidate_label (i));
        tmp_str += ". ";
        tmp_str += utf8_wcstombs (table.get_candidate (
                                      i + table.get_current_page_start ()));
        gtk_label_set_text (GTK_LABEL (label), tmp_str.c_str ());

        if (table.is_cursor_visible () &&
            i == table.get_cursor_pos_in_current_page ())
            gtk_widget_add_css_class (label, "selected");
        else
            gtk_widget_remove_css_class (label, "selected");

        gtk_widget_set_visible (label, TRUE);
    }

    if (m_lookup_table_visible)
        rearrange_helper_window ();
}

void
AnthyHelper::update_spot_location (int x, int y)
{
    spot_location_x = x;
    spot_location_y = y;

    if (!m_initialized)
        return;

    if (m_lookup_table_visible || 
        m_aux_string_visible)
        move_helper_window_to_spot_location ();
    else if (m_note_visible)
        move_window (m_note_window, spot_location_x, spot_location_y);

    rearrange_helper_window ();
}

void
AnthyHelper::show_note ()
{
    if (!m_initialized ||
        m_note_visible)
        return;

    m_note_visible = true;

    gtk_widget_set_visible (m_note_window, TRUE);

    if (m_lookup_table_visible || m_aux_string_visible)
    {
        int width, height;
        get_widget_size (m_helper_vbox, width, height);
        move_window (m_note_window,
                     m_helper_window_x + width, spot_location_y);
    }
    else
    {
        move_window (m_note_window, spot_location_x, spot_location_y);
    }

    rearrange_note_window ();
}

void
AnthyHelper::hide_note ()
{
    if (!m_initialized ||
        !m_note_visible)
        return;

    m_note_visible = false;

    gtk_widget_set_visible (m_note_window, FALSE);
}

void
AnthyHelper::update_note (const WideString &str)
{
    if (!m_initialized)
        return;

    gtk_label_set_text (GTK_LABEL (m_note_label),
                        utf8_wcstombs(str).c_str());

    rearrange_note_window ();
}

void
AnthyHelper::updated_screen (int screen_num)
{
    // GTK4 has no GdkScreen; the monitor under the caret is used instead.
    if (!m_initialized)
        return;

    move_helper_window_to_spot_location ();
    rearrange_helper_window ();
}

static void
select_candidate (GtkGestureClick *gesture,
                  int              n_press,
                  double           x,
                  double           y,
                  gpointer         data)
{
    InputContext input_context = helper->get_input_context ();
    int index = GPOINTER_TO_INT (data);

    Transaction send;
    send.put_command (SCIM_ANTHY_TRANS_CMD_SELECT_CANDIDATE);
    send.put_data ((uint32) index);
    helper_agent.send_imengine_event (input_context.ic,
                                      input_context.ic_uuid,
                                      send);
}

void
AnthyHelper::allocate_candidates_label (int size)
{
    for (int i = m_candidates.size (); i < size; i++)
    {
        GtkWidget *label = gtk_label_new ("");
        gtk_label_set_xalign (GTK_LABEL (label), 0.0);
        gtk_widget_add_css_class (label, "anthy-candidate");
        gtk_widget_set_visible (label, FALSE);
        gtk_box_append (GTK_BOX (m_lookup_table_vbox), label);

        GtkGesture *click = gtk_gesture_click_new ();
        g_signal_connect (click, "pressed",
                          G_CALLBACK (select_candidate),
                          GINT_TO_POINTER (i));
        gtk_widget_add_controller (label, GTK_EVENT_CONTROLLER (click));

        m_candidates.push_back (label);
    }
}

void
AnthyHelper::move_helper_window_to_spot_location ()
{
    move_window (m_helper_window, spot_location_x, spot_location_y);
    m_helper_window_x = spot_location_x;
    m_helper_window_y = spot_location_y;

    if (m_note_visible)
    {
        int width, height;
        get_widget_size (m_helper_vbox, width, height);
        move_window (m_note_window,
                     m_helper_window_x + width, spot_location_y);
    }
}

void
AnthyHelper::rearrange_helper_window ()
{
    if (!m_initialized)
        return;

    int screen_width, screen_height;
    get_screen_size (screen_width, screen_height);

    int helper_window_width, helper_window_height;
    get_widget_size (m_helper_vbox, helper_window_width, helper_window_height);
    bool need_to_move = false;

    // confines the helper window to screen size
    if ((m_helper_window_x + helper_window_width) >= screen_width)
    {
        need_to_move = true;
        m_helper_window_x = screen_width - helper_window_width;
    }

    if ((m_helper_window_y + helper_window_height) >= screen_height)
    {
        need_to_move = true;
        m_helper_window_y = screen_height - helper_window_height;
    }

    if (need_to_move)
    {
        move_window (m_helper_window, m_helper_window_x, m_helper_window_y);

        if (m_note_visible)
            rearrange_note_window ();
    }
}

void
AnthyHelper::rearrange_note_window (void)
{
    int screen_width, screen_height;
    get_screen_size (screen_width, screen_height);

    int note_window_width, note_window_height;
    get_widget_size (m_note_label, note_window_width, note_window_height);
    int note_window_x, note_window_y;
    bool need_to_move = false;

    if (m_aux_string_visible || m_lookup_table_visible)
    {
        int helper_window_width, helper_window_height;
        get_widget_size (m_helper_vbox, helper_window_width, helper_window_height);

        note_window_x = m_helper_window_x + helper_window_width;
        note_window_y = spot_location_y;

        if ((note_window_x + note_window_width) >= screen_width)
        {
            need_to_move = true;
            note_window_x = m_helper_window_x - note_window_width;
        }
    }
    else
    {
        note_window_x = spot_location_x;
        note_window_y = spot_location_y;

        if ((note_window_x + note_window_width) >= screen_width)
        {
            need_to_move = true;
            note_window_x = screen_width - note_window_width;
        }
    }

    if ((note_window_y + note_window_height) >= screen_height)
    {
        need_to_move = true;
        note_window_y = screen_height - note_window_height;
    }

    if (need_to_move)
        move_window (m_note_window, note_window_x, note_window_y);
}

// GTK4 removed gtk_widget_modify_bg/fg/font (); the configured colors and
// fonts are applied through one style sheet instead.
static String
css_color (const GdkRGBA &color)
{
    gchar *str = gdk_rgba_to_string (&color);
    String ret (str);
    g_free (str);
    return ret;
}

static String
css_font (const String &font)
{
    if (font.empty ())
        return String ();

    PangoFontDescription *desc = pango_font_description_from_string (font.c_str ());
    String css;
    char buf[64];

    const char *family = pango_font_description_get_family (desc);
    if (family && *family) {
        css += "font-family: \"";
        css += family;
        css += "\"; ";
    }

    gint size = pango_font_description_get_size (desc);
    if (size > 0) {
        g_snprintf (buf, sizeof (buf), "font-size: %g%s; ",
                    (double) size / PANGO_SCALE,
                    pango_font_description_get_size_is_absolute (desc) ? "px" : "pt");
        css += buf;
    }

    g_snprintf (buf, sizeof (buf), "font-weight: %d; ",
                (int) pango_font_description_get_weight (desc));
    css += buf;

    switch (pango_font_description_get_style (desc)) {
    case PANGO_STYLE_ITALIC:  css += "font-style: italic; ";  break;
    case PANGO_STYLE_OBLIQUE: css += "font-style: oblique; "; break;
    default:                  css += "font-style: normal; ";  break;
    }

    pango_font_description_free (desc);
    return css;
}

void
AnthyHelper::update_style ()
{
    if (!m_css_provider)
        return;

    String lookup_font = css_font (get_font_from_key (String (LOOKUP_FONT)));
    String note_font   = css_font (get_font_from_key (String (SCIM_ANTHY_CONFIG_NOTE_FONT)));

    String css;
    css += "window.anthy-helper { padding: 1px; background-color: "
        + css_color (get_color_from_key (String (SCIM_ANTHY_CONFIG_LOOKUP_BORDER_COLOR)))
        + "; }\n";
    css += "label.anthy-candidate { padding: 1px 4px; background-color: "
        + css_color (get_color_from_key (String (NORMAL_BG_COLOR)))
        + "; color: "
        + css_color (get_color_from_key (String (NORMAL_TEXT_COLOR)))
        + "; " + lookup_font + "}\n";
    css += "label.anthy-candidate.selected { background-color: "
        + css_color (get_color_from_key (String (ACTIVE_BG_COLOR)))
        + "; color: "
        + css_color (get_color_from_key (String (ACTIVE_TEXT_COLOR)))
        + "; }\n";
    css += "label.anthy-aux { background-color: "
        + css_color (get_color_from_key (String (SCIM_ANTHY_CONFIG_AUX_BG_COLOR)))
        + "; color: "
        + css_color (get_color_from_key (String (SCIM_ANTHY_CONFIG_AUX_TEXT_COLOR)))
        + "; " + lookup_font + "}\n";
    css += "window.anthy-note { padding: 1px; background-color: "
        + css_color (get_color_from_key (String (SCIM_ANTHY_CONFIG_NOTE_BORDER_COLOR)))
        + "; }\n";
    css += "label.anthy-note-label { background-color: "
        + css_color (get_color_from_key (String (SCIM_ANTHY_CONFIG_NOTE_BG_COLOR)))
        + "; color: "
        + css_color (get_color_from_key (String (SCIM_ANTHY_CONFIG_NOTE_TEXT_COLOR)))
        + "; " + note_font + "}\n";

    gtk_css_provider_load_from_string (m_css_provider, css.c_str ());
}
