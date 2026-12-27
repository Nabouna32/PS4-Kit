# SPDX-License-Identifier: MIT
# À sourcer après choix explicite des deux préfixes et PKG_CONFIG_LIBDIR.
: "${XSLT_PREFIX:?Préfixe libxslt explicite requis}"
XSLT_INCLUDEDIR=$("$XSLT_PREFIX/bin/xslt-config" --cflags) || return 1
XSLT_LIBS=$("$XSLT_PREFIX/bin/xslt-config" --libs) || return 1
XSLT_LIBDIR="-L$XSLT_PREFIX/lib"
XSLT_PRIVATE_LIBS=""
MODULE_VERSION="xslt-1.1.45"
