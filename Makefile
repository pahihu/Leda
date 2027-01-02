###-----------------------------------------------------------------------------
### Title: Makefile
###  Maintainer: Henry G. Weller
###   make
###    Build 'lc' for the default target (opt)
###   make TARGET=debug
###    Build debug
###-----------------------------------------------------------------------------
P_DIR = .
include $(P_DIR)/Make/Makefile.config

###-----------------------------------------------------------------------------
### Default build
###-----------------------------------------------------------------------------
.PHONY: all
all: lc$(EXE)

.PHONY: lc
lc$(EXE):
	$M $(MAKE) -C Src

###-----------------------------------------------------------------------------
### Test commands
###-----------------------------------------------------------------------------
.PHONY: test
test: lc$(EXE)
	$M $(MAKE) -C Test

.PHONY: test-picat test-picat-native
test-picat: lc$(EXE)
	$M $(MAKE) -C Test picat-regression

test-picat-native: lc$(EXE)
	$M $(MAKE) -C Test picat-native-regression

.PHONY: test-db test-db-native test-db-postgres test-db-postgres-native
test-db: lc$(EXE)
	$M $(MAKE) -C Test db-regression
test-db-native: lc$(EXE)
	$M $(MAKE) -C Test db-regression-native
test-db-postgres: lc$(EXE)
	$M $(MAKE) -C Test db-postgres
test-db-postgres-native: lc$(EXE)
	$M $(MAKE) -C Test db-postgres-native

.PHONY: native-runtime test-native test-native-sanitize
native-runtime: lc$(EXE)

test-native: lc$(EXE)
	$M $(MAKE) -C Test native-regression

test-native-sanitize:
	$M $(MAKE) test-native TARGET=sanitize

.PHONY: benchmark-native release-check
benchmark-native: lc$(EXE)
	$M $(MAKE) -C Test benchmark-native

release-check:
	$M $(MAKE) test
	$M $(MAKE) test-native

.PHONY: test-sanitize test-gc
test-sanitize:
	$M $(MAKE) test TARGET=sanitize
	$M $(MAKE) test-gc TARGET=sanitize

test-gc: lc$(EXE)
	$M $(MAKE) -C Test gc-stress

###-----------------------------------------------------------------------------
### Miscellaneous commands
###-----------------------------------------------------------------------------
include $(P_DIR)/Make/Makefile.rules

# README.md and index.md are maintained Markdown sources; HTML is optional.
.PHONY: README
README: index.html

index.html: index.md
	$M pandoc -f gfm -t html5 --standalone -M title="Leda: Multiparadigm Programming" $< -o $@

.PHONY: doc
doc: README
	$M $(MAKE) -C Doc

.PHONY: pack
pack:
	$M tar czf leda.tar.gz \
	    Makefile .gitignore COPYING README.md index.md AGENTS.md \
	    Make \
	    Src/Makefile Src/gram.y Src/lexer.l Src/*.c Src/*.h \
	    Doc/Makefile Doc/*.md Doc/BoehmBenchmark.csv \
	    Doc/cprog.sty Doc/refmanual.tex Doc/grammar.tex Doc/std.tex \
	    Doc/trouble.tex Papers/*.pdf \
	    Lib/*.led Lib/README.md \
	    Test/README.md Test/Makefile Test/*.led Test/*.ref Test/*.sh Test/*.py Test/*.c \
	    Test/chap17input Test/concordanceInput Test/ref Test/ref64 \
	    Test/Picat/*.led Test/Picat/*.md Test/Picat/*.py


.PHONY: clean
clean:
	$M $(MAKE) -C Src distclean
	$H $(MAKE) -C Doc distclean
	$H $(MAKE) -C Test distclean

###-----------------------------------------------------------------------------

.PHONY: test-net test-net-native
test-net: lc$(EXE)
	$M $(MAKE) -C Test net-regression
test-net-native: lc$(EXE)
	$M $(MAKE) -C Test net-regression-native
