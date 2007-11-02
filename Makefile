 #
## exotic - extatic.org test infrastructure
## Copyright (c) 2007, Jan Vidar Krey <janvidar@extatic.org>
 #

VERSION   := 0.4
CFLAGS    += -fPIC -DVERSION=\"$(VERSION)\" -g
PREFIX    ?= /usr/local

DATE=$(shell date)

exotic_LIBNAME := libexotic.so
exotic_SOURCES := src/autotest.c
exotic_OBJECTS := src/autotest.o
	
.PHONY: all clear

all: $(exotic_LIBNAME) exotic

$(exotic_LIBNAME): $(exotic_OBJECTS)
	$(CC) -shared -Wl,-soname,$(exotic_LIBNAME) -o $(exotic_LIBNAME) $^ -g

exotic_pre: src/skel_exotic
	@cat $^ | sed s/__VERSION__/$(VERSION)/ | sed s/__DATE__/"$(DATE)"/ > $@

exotic_standalone_autotest: exotic_pre src/autotest.h src/autotest.c
	@cat $< > $@ && \
	echo "sub standalone_include_exotic_h {" >> $@ && \
	echo "print '" >> $@  && \
	cat src/autotest.h | sed "s/'/\\\'/g" >> $@ && \
	echo "'; }" >> $@  && \
	echo "sub standalone_include_exotic_c {" >> $@ && \
	echo "print '" >> $@  && \
	cat src/autotest.c | sed "s/'/\\\'/g" | sed 's/VERSION/\"\$${version}\"/g' >> $@  && \
	echo >> $@  && \
	echo "static void exotic_version() {" >> $@  && \
	echo "	printf(\"exotic $(VERSION)-standalone\\\n\\\n\");" >> $@  && \
	echo "	printf(\"Copyright (C) 2007 Jan Vidar Krey, janvidar@extatic.org\\\n\");" >> $@ && \
	echo "	printf(\"This is free software with ABSOLUTELY NO WARRANTY.\\\n\\\n\");" >> $@ && \
	echo "}" >> $@ && \
	echo "'; }" >> $@ && \
	echo >> $@
	@rm $<

exotic: exotic_standalone_autotest
	@mv $< $@
	@chmod 755 $@

src/autotest.o: src/autotest.c

clean:
	@$(RM) *.o src/*.o core
	@$(RM) $(exotic_LIBNAME) exotic testme*

install: all
	@mkdir -p $(PREFIX)/include/exotic/
	@mkdir -p $(PREFIX)/bin/
	@mkdir -p $(PREFIX)/lib/
	@cp src/autotest.h $(PREFIX)/include/exotic/exotic.h
	@cp exotic $(PREFIX)/bin
	@cp $(exotic_LIBNAME) $(PREFIX)/src/$(exotic_LIBNAME).$(VERSION)
	@./bin/install_lib.sh $(exotic_LIBNAME) $(VERSION) $(PREFIX)

testme.tcc: all
	@echo "EXO_TEST(pass, { return 1; });" > testme.tcc
	@echo "EXO_TEST(fail, { return 1; });" >> testme.tcc

testme_standalone: testme.tcc
	./exotic --standalone testme.tcc > $@.c
	$(CC) -o $@ $@.c
	./$@

testme: testme.tcc
	./exotic testme.tcc > $@.c
	$(CC) -o $@ $@.c -L. -lexotic
	./$@

test: testme test
