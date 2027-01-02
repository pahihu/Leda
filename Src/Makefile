###-----------------------------------------------------------------------------
### Title: Makefile
###  Maintainer: Henry G. Weller
###   make
###    Build Leda compiler 'lc' for the default target (optimized)
###-----------------------------------------------------------------------------
P_DIR = ..
DIR = /
include $(P_DIR)/Make/Makefile.config

###-----------------------------------------------------------------------------
### Set the default target
###-----------------------------------------------------------------------------
TARGET = opt

###-----------------------------------------------------------------------------
### Source files
###-----------------------------------------------------------------------------
SOURCES =	\
    lexer.l     \
    gram.y      \
    lc.c        \
    gen.c       \
    interp.c	\
    native.c    \
    db.c        \
    json.c      \
    net.c       \
    types.c	\
    $(GC_SOURCE)

###-----------------------------------------------------------------------------
### Name of executable
###-----------------------------------------------------------------------------
ifeq ($(GC),boehm)
GC_SOURCE = memory_boehm.c
else
GC_SOURCE = memory.c
endif
PRODUCT = lc

###-----------------------------------------------------------------------------
### Include the build rules
###-----------------------------------------------------------------------------
include $(P_DIR)/Make/Makefile.build

clean:
	$M rm -rf $(OBJDIR)

###-----------------------------------------------------------------------------

# A parser-free runtime for C99 executables emitted by lc -C.
NATIVE_LIBRARY = $(OBJDIR)/libleda.a
.PHONY: native-runtime
native-runtime: $(NATIVE_LIBRARY)
postbuild: native-runtime

$(OBJDIR)/native-runtime.o: interp.c interp.h lc.h memory.h native_runtime.h numeric.h db.h json.h net.h | $(OBJDIR)
	$(CC) $(CFLAGS) -DLEDA_NATIVE_RUNTIME -c interp.c -o $@

$(NATIVE_LIBRARY): $(OBJDIR)/native-runtime.o $(OBJDIR)/$(GC_SOURCE).o $(OBJDIR)/db.c.o $(OBJDIR)/json.c.o $(OBJDIR)/net.c.o
	$(AR) rcs $@ $^
	$(RANLIB) $@

# The lexer's numeric token union comes from the current generated parser.
$(OBJDIR)/lexer.l.o: $(OBJDIR)/gram.y.h
