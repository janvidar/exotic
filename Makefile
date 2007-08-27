 #
## exotic - extatic.org test infrastructure
## Copyright (c) 2007, Jan Vidar Krey <janvidar@extatic.org>
 #

VERSION   :=0.3.1
CXXFLAGS  += -fPIC -DVERSION=\"$(VERSION)\"
GCC       ?= gcc
PREFIX    ?= /usr/local

DATE=$(shell date)

exotic_LIBNAME := libexotic.so
exotic_SOURCES := lib/autotest.cpp
exotic_OBJECTS := lib/autotest.o
	
.PHONY: all clear

all: $(exotic_LIBNAME) exotic

$(exotic_LIBNAME): $(exotic_OBJECTS)
	$(GCC) -shared -Wl,-soname,$(exotic_LIBNAME) -o $(exotic_LIBNAME) $^ -lc

exotic: bin/exotic
	@cat $^ | sed s/__VERSION__/$(VERSION)/ | sed s/__DATE__/"$(DATE)"/ > $@
	@chmod 755 $@

# generated_tests.cpp: lib/autotest.o
#	$(shell $(PERL) $(COREDIR)/test/autotests/bin/create_tests.pl $(autotest_SOURCES) > generated_tests.cpp )

lib/autotest.o: lib/autotest.cpp

clean:
	@$(RM) *.o lib/*.o core
	@$(RM) $(exotic_LIBNAME) exotic

install: all
	@mkdir -p $(PREFIX)/include/exotic/
	@mkdir -p $(PREFIX)/bin/
	@mkdir -p $(PREFIX)/lib/
	@cp lib/autotest.h $(PREFIX)/include/exotic/exotic.h
	@cp exotic $(PREFIX)/bin
	@cp $(exotic_LIBNAME) $(PREFIX)/lib/$(exotic_LIBNAME).$(VERSION)
	@./bin/install_lib.sh $(exotic_LIBNAME) $(VERSION) $(PREFIX)

