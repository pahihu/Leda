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

README.org: index.org
	$M sed 's%file:%http://henry.github.com/Leda/%' $< > $@

.PHONY: README
README: index.html README.org

.PHONY: doc
doc: README
	$M $(MAKE) -C Doc

.PHONY: pack
pack:
	$M tar czf leda.tar.gz \
	    Makefile .gitignore COPYING README.org index.org \
	    Make \
	    Src/Makefile Src/gram.y Src/lexer.l Src/*.c Src/*.h \
	    Doc/Makefile Doc/ReleaseNotes.org Doc/NativeRelease.org Doc/CLP.org Doc/BoehmBenchmark.csv \
	    Doc/cprog.sty Doc/refmanual.tex Doc/grammar.tex Doc/std.tex \
	    Doc/trouble.tex \
	    Test/README.org Test/Makefile Test/*.led Test/chap17input \
	    Test/concordanceInput Test/ref Test/amd64.ref \
	    Test/native-run.sh Test/native-benchmark.py Test/native-semantics.ref AGENTS.md \
	    Test/clp-search.ref Test/clp-domains.ref Test/clp-errors.sh Test/clp-fd.ref Test/clp-fd-compressed.ref Test/clp-fd-schedule-search.ref Test/clp-fd-flex-search.ref Test/clp-fd-sequence-search.ref Test/clp-fd-schedule-interval.ref Test/clp-fd-queue.ref Test/clp-fd-gc.ref Test/clp-fd-global.ref Test/clp-fd-global-gc.ref Test/clp-fd-global-check.py Test/clp-fd-expr.ref Test/clp-fd-advanced.ref Test/clp-fd-advanced-gc.ref Test/clp-fd-advanced-check.py Test/clp-fd-graph.ref Test/clp-fd-graph-gc.ref Test/clp-fd-graph-check.py Test/clp-fd-propagation.ref Test/clp-fd-propagation-gc.ref Test/clp-fd-propagation-check.py Test/clp-fd-flexible.ref Test/clp-fd-flexible-gc.ref Test/clp-fd-flexible-check.py Test/clp-fd-resource.ref Test/clp-fd-resource-gc.ref Test/clp-fd-resource-check.py Test/clp-fd-resource-bench.py Test/clp-fd-schedule-scale.py Test/clp-fd-incremental.ref Test/clp-fd-incremental-gc.ref Test/clp-fd-incremental-check.py Test/clp-fd-sequence.ref Test/clp-fd-sequence-gc.ref Test/clp-fd-sequence-check.py Test/clp-fd-large-schedule.ref Test/clp-fd-ttef.ref Test/clp-fd-ttef-gc.ref Test/clp-fd-ttef-check.py Test/clp-fd-partial-energy.ref Test/clp-fd-partial-energy-check.py Test/clp-fd-large-energy.ref Test/clp-fd-large-energy-check.py Test/clp-fd-jobshop.ref Test/clp-fd-vrptw.ref Test/clp-fd-vrptw-opt.ref Test/clp-fd-seqvars.ref Test/clp-fd-seqvars-gc.ref Test/clp-fd-seqvars-check.py Test/clp-fd-seqprojection.ref Test/clp-fd-seqprojection-check.py Test/clp-fd-seqchain.ref Test/clp-fd-seqchain-check.py Test/clp-syntax.ref Test/clp-linear.ref Test/clp-linear-opt.ref Test/clp-linear-gc.ref Test/clp-linear-check.py \
	    Test/clp-tree.ref Test/clp-tree-gc.ref Test/clp-tree-check.py Test/clp-revised-class.ref Test/clp-revised-enum.ref Test/clp-revised-array.ref Test/clp-revised-queens.ref Test/clp-revised-shared.ref Test/clp-revised-generics.ref Test/clp-revised-reduce.ref Test/clp-revised-aliases.ref Test/clp-revised-polymorphism.ref Test/clp-revised-method-functions.ref Test/clp-revised-method-coercion.ref Test/clp-legacy-method-selection.ref Test/clp-revised-bounds.ref Test/clp-revised-specificity.ref Test/clp-revised-inference.ref Test/clp-revised-constructors.ref Test/clp-revised-generic-arrays.ref Test/clp-revised-forward.ref Test/clp-revised-family.ref Test/clp-array-errors.sh \
	    Test/clp-revised-method-members.ref Test/clp-revised-generic-method-members.ref Test/clp-revised-literals.ref Test/clp-literal-errors.sh Test/clp-revised-function-variance.ref \
	    Test/native-unbox.sh Test/native-unbox.ref \
	    Test/native-locals.sh Test/native-locals.ref \
	    Test/native-calls.sh Test/native-calls.ref \
	    Test/native-arrays.sh Test/native-arrays.ref Test/native-array-storage.c \
	    Test/native-fields.sh Test/native-fields.ref Test/native-field-storage.c \
	    Test/native-interproc.sh Test/native-interproc.ref Test/native-interproc-runtime.c Test/native-gc-runtime.c Test/native-interproc-deep.ref \
	    Test/numeric-errors.sh Test/string-runtime.sh Test/native-string-runtime.c Test/native-string-primitives.sh Test/native-real-bits.sh Test/numeric4.ref Test/numeric8.ref \
	    Test/ref64 Test/amd64-64.ref

.PHONY: clean
clean:
	$M $(MAKE) -C Src distclean
	$H $(MAKE) -C Doc distclean
	$H $(MAKE) -C Test distclean

###-----------------------------------------------------------------------------
