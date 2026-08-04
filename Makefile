 #
## exotic - extatic.org test infrastructure
## Copyright (c) 2007, Jan Vidar Krey <janvidar@extatic.org>
## SPDX-License-Identifier: MIT
 #

VERSION   := 0.6.0
SOVERSION := 1

PREFIX    ?= /usr/local
DESTDIR   ?=
CFLAGS    += -DVERSION=\"$(VERSION)\" -g
PICFLAGS  := -fPIC
AR        ?= ar
RANLIB    ?= ranlib
INSTALL   ?= install

exotic_LIBNAME    := libexotic.so
exotic_STATICNAME := libexotic.a
exotic_MAINNAME   := libexotic_main.a

.PHONY: all clean check test install uninstall

all: $(exotic_LIBNAME) $(exotic_STATICNAME) $(exotic_MAINNAME) exotic exotic.pc

# -- library ----------------------------------------------------------------

src/autotest.o: src/autotest.c src/autotest.h
	$(CC) $(CFLAGS) $(PICFLAGS) -c -o $@ $<

src/autotest.static.o: src/autotest.c src/autotest.h
	$(CC) $(CFLAGS) -c -o $@ $<

src/exotic_main.o: src/exotic_main.c src/autotest.h
	$(CC) $(CFLAGS) -c -o $@ $<

$(exotic_LIBNAME): src/autotest.o
	$(CC) -shared -Wl,-soname,$(exotic_LIBNAME).$(SOVERSION) -o $@ $^ -g

$(exotic_STATICNAME): src/autotest.static.o
	$(AR) rc $@ $^
	$(RANLIB) $@

$(exotic_MAINNAME): src/exotic_main.o
	$(AR) rc $@ $^
	$(RANLIB) $@

# -- generator --------------------------------------------------------------

exotic: src/skel_exotic.in src/autotest.h src/autotest.c bin/mkexotic.sh
	@sh bin/mkexotic.sh src/skel_exotic.in $(VERSION) src/autotest.h src/autotest.c $@
	@perl -c $@ 2>/dev/null || { echo "generated $@ does not compile"; exit 1; }

exotic.pc: exotic.pc.in
	@sed -e 's|@PREFIX@|$(PREFIX)|g' -e 's|@VERSION@|$(VERSION)|g' $< > $@

# -- tests ------------------------------------------------------------------

check: all
	@sh tests/run_tests.sh

test: check

# -- install ----------------------------------------------------------------

install: all
	$(INSTALL) -d $(DESTDIR)$(PREFIX)/bin
	$(INSTALL) -d $(DESTDIR)$(PREFIX)/lib/pkgconfig
	$(INSTALL) -d $(DESTDIR)$(PREFIX)/include/exotic
	$(INSTALL) -m 644 src/autotest.h $(DESTDIR)$(PREFIX)/include/exotic/exotic.h
	$(INSTALL) -m 755 exotic $(DESTDIR)$(PREFIX)/bin/exotic
	$(INSTALL) -m 644 $(exotic_STATICNAME) $(DESTDIR)$(PREFIX)/lib/
	$(INSTALL) -m 644 $(exotic_MAINNAME) $(DESTDIR)$(PREFIX)/lib/
	$(INSTALL) -m 644 exotic.pc $(DESTDIR)$(PREFIX)/lib/pkgconfig/
	@sh bin/install_lib.sh $(exotic_LIBNAME) $(VERSION) $(SOVERSION) $(DESTDIR)$(PREFIX)

uninstall:
	$(RM) $(DESTDIR)$(PREFIX)/bin/exotic
	$(RM) $(DESTDIR)$(PREFIX)/include/exotic/exotic.h
	$(RM) $(DESTDIR)$(PREFIX)/lib/$(exotic_STATICNAME)
	$(RM) $(DESTDIR)$(PREFIX)/lib/$(exotic_MAINNAME)
	$(RM) $(DESTDIR)$(PREFIX)/lib/pkgconfig/exotic.pc
	$(RM) $(DESTDIR)$(PREFIX)/lib/$(exotic_LIBNAME)*
	@rmdir $(DESTDIR)$(PREFIX)/include/exotic 2>/dev/null || true

clean:
	$(RM) src/*.o core
	$(RM) $(exotic_LIBNAME) $(exotic_STATICNAME) $(exotic_MAINNAME)
	$(RM) exotic exotic.pc
	$(RM) -r tests/build
