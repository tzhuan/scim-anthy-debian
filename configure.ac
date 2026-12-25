# Process this file with autoconf to produce a configure script.
AC_PREREQ([2.69])

m4_define([scim_anthy_major_version], [1])
m4_define([scim_anthy_minor_version], [5])
m4_define([scim_anthy_micro_version], [0])
m4_define([scim_anthy_version],
          [scim_anthy_major_version.scim_anthy_minor_version.scim_anthy_micro_version])

AC_INIT([scim-anthy], [scim_anthy_version], [https://github.com/scim-im/scim-anthy/issues])
AC_CONFIG_SRCDIR([src/scim_anthy_imengine.cpp])
AC_CONFIG_HEADERS([config.h])
AC_CONFIG_AUX_DIR([build-aux])
AC_CONFIG_MACRO_DIR([m4])

SCIM_ANTHY_MAJOR_VERSION=scim_anthy_major_version
SCIM_ANTHY_MINOR_VERSION=scim_anthy_minor_version
SCIM_ANTHY_MICRO_VERSION=scim_anthy_micro_version

SCIM_ANTHY_VERSION=scim_anthy_version

AC_SUBST(SCIM_ANTHY_MAJOR_VERSION)
AC_SUBST(SCIM_ANTHY_MINOR_VERSION)
AC_SUBST(SCIM_ANTHY_MICRO_VERSION)
AC_SUBST(SCIM_ANTHY_VERSION)

# Init automake stuff
AM_INIT_AUTOMAKE([foreign])

# Init gettext
AM_GNU_GETTEXT([external])
AM_GNU_GETTEXT_VERSION([0.21])

GETTEXT_PACKAGE=scim-anthy
AC_SUBST(GETTEXT_PACKAGE)
AC_DEFINE_UNQUOTED(GETTEXT_PACKAGE,"$GETTEXT_PACKAGE", [The gettext domain])

# Init libtool
LT_INIT([dlopen disable-static])

# Checks for programs.
AC_PROG_CXX
AC_PROG_CC
AC_LANG([C++])

# Checks for libraries.

SCIM_VERSION=1.5.0
AC_SUBST(SCIM_VERSION)

PKG_CHECK_MODULES(SCIM, [scim >= $SCIM_VERSION])

# The setup module and the helper are GTK4 programs.
PKG_CHECK_MODULES(SCIM_GTKUTILS, [scim-gtkutils >= $SCIM_VERSION gtk4 >= 4.12],
                  [SCIM_HAS_GTKUTILS=yes], [SCIM_HAS_GTKUTILS=no])

AM_CONDITIONAL(SCIM_BUILD_SETUP,  [test "$SCIM_HAS_GTKUTILS" = "yes"])
AM_CONDITIONAL(SCIM_BUILD_HELPER, [test "$SCIM_HAS_GTKUTILS" = "yes"])

# The helper places its lookup window at the caret through Xlib, which only
# works on X11; elsewhere the engine falls back to the panel.
AC_ARG_WITH(x11,
    AS_HELP_STRING([--without-x11], [do not place the helper windows on X11]),
    [], [with_x11=check])
SCIM_ANTHY_HAVE_X11=no
if test "x$SCIM_HAS_GTKUTILS" = "xyes" && test "x$with_x11" != "xno"; then
  PKG_CHECK_MODULES(X11, [gtk4-x11 x11],
                    [SCIM_ANTHY_HAVE_X11=yes],
                    [if test "x$with_x11" = "xyes"; then
                       AC_MSG_ERROR([gtk4-x11 and x11 are required for --with-x11])
                     fi])
fi
if test "x$SCIM_ANTHY_HAVE_X11" = "xyes"; then
  AC_DEFINE(SCIM_ANTHY_HAVE_X11, 1, [Define to 1 to place the helper windows on X11.])
fi

AC_CHECK_FUNCS([gettimeofday])

# Checks for anthy. Prefer anthy-unicode; any anthy will do otherwise, as
# the old date-style versions (9100h) and the maintained fork (0.4) do not
# compare.
PKG_CHECK_MODULES(ANTHY, [anthy-unicode], [], [
    PKG_CHECK_MODULES(ANTHY, [anthy])
])

# libtool option to control which symbols are exported
# right now, symbols starting with _ are not exported
LIBTOOL_EXPORT_OPTIONS='-export-symbols-regex "^[[^_]].*"'
AC_SUBST(LIBTOOL_EXPORT_OPTIONS)

# Extra args.
AC_ARG_ENABLE(debug,
    AS_HELP_STRING([--enable-debug], [turn on debugging]),
    [], [enable_debug=no])
if test "x$enable_debug" = "xyes"; then
  CFLAGS="$CFLAGS -g"
  CXXFLAGS="$CXXFLAGS -g"
  SCIM_DEBUG_FLAGS="-DENABLE_DEBUG=1"
else
  SCIM_DEBUG_FLAGS=""
fi
AC_SUBST(SCIM_DEBUG_FLAGS)

SCIM_DATADIR=`$PKG_CONFIG --variable=scimdatadir scim`
SCIM_ICONDIR=`$PKG_CONFIG --variable=icondir scim`
SCIM_MODULEDIR=`$PKG_CONFIG --variable=moduledir scim`

if test "x$SCIM_DATADIR" = "x"; then
  SCIM_DATADIR=${datadir}/scim
fi

if test "x$SCIM_ICONDIR" = "x"; then
  SCIM_ICONDIR=${datadir}/scim/icons
fi

if test "x$SCIM_MODULEDIR" = "x"; then
  SCIM_MODULEDIR=${libdir}/scim-1.0
fi

SCIM_ANTHY_DATADIR=${SCIM_DATADIR}/Anthy

AC_SUBST(SCIM_DATADIR)
AC_SUBST(SCIM_ICONDIR)
AC_SUBST(SCIM_MODULEDIR)
AC_SUBST(SCIM_ANTHY_DATADIR)

AC_CONFIG_FILES([
Makefile
po/Makefile.in
src/Makefile
data/Makefile
])

AC_OUTPUT
