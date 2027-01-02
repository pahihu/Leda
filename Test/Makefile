###-----------------------------------------------------------------------------
### Title: Makefile
###  Maintainer: Henry G. Weller
###   make
###    Regression tests for 'lc' for the default target.
###    Missing, chap6c which seg-faults
###-----------------------------------------------------------------------------
P_DIR = ..
DIR = /
include $(P_DIR)/Make/Makefile.config

###-----------------------------------------------------------------------------
### Set the default target
###-----------------------------------------------------------------------------
TARGET = opt

###-----------------------------------------------------------------------------
LC = $(RUNNER) $(OBJDIR)/lc$(EXE) -I../Lib
WORD_BYTES = $(shell $(RUNNER) $(OBJDIR)/lc$(EXE) --word-size)
BOOK_REF = $(if $(filter 8,$(WORD_BYTES)),ref64,ref)
GC_REF = $(if $(filter 8,$(WORD_BYTES)),amd64-64.ref,amd64.ref)

regression: $(OBJDIR)/lc$(EXE) std-collections db-regression net-regression
	@$(LC) chap2a.led > log
	@$(LC) chap2b.led >> log
	@$(LC) chap2c.led >> log
	@$(LC) chap2d.led >> log
	@$(LC) chap2e.led >> log
	@$(LC) chap2f.led >> log
	@$(LC) chap3.led >> log
	@$(LC) chap4a.led >> log
	@$(LC) chap4b.led >> log
	@$(LC) chap4c.led >> log
	@$(LC) chap5.led >> log
	@$(LC) chap6a.led >> log
	@$(LC) chap6b.led >> log
	@$(LC) chap6d.led >> log
	@$(LC) chap6e.led >> log
	@$(LC) chap6f.led >> log
	@$(LC) chap7a.led >> log
	@$(LC) chap7b.led >> log
	@$(LC) chap7c.led >> log
	@$(LC) chap7d.led >> log
	@$(LC) chap8a.led >> log
	@$(LC) chap8c.led < concordanceInput >> log
	@$(LC) chap9.led >> log
	@$(LC) chap11.led >> log
	@$(LC) chap14.led >> log
	@$(LC) chap15a.led >> log
	@$(LC) chap15b.led >> log
	@$(LC) chap15c.led >> log
	@$(LC) chap15d.led >> log
	@$(LC) chap16.led >> log
	@$(LC) chap17.led < chap17input >> log
	@$(LC) chap19a.led >> log
	@$(LC) chap19b.led >> log
	@$(LC) chap19c.led >> log
	@$(LC) chap20a.led >> log
	@$(LC) chap20b.led >> log
	@$(LC) chap20c.led >> log
	@$(LC) -m 500000 chap20d.led >> log
	@$(LC) chap21.led >> log
	@diff --ignore-space-change $(BOOK_REF) log
	@$(LC) -m 1000 amd64.led > amd64.log
	@diff --ignore-space-change $(GC_REF) amd64.log
	@$(LC) -m 1000 numeric$(WORD_BYTES).led > numeric.log
	@diff --ignore-space-change numeric$(WORD_BYTES).ref numeric.log
	@sh ./numeric-errors.sh $(WORD_BYTES) $(LC)
	@sh ./string-runtime.sh $(LC)
	@$(LC) -m 1000 native-unbox.led > native-unbox.log
	@diff --ignore-space-change native-unbox.ref native-unbox.log
	@$(LC) -m 1000 native-locals.led > native-locals.log
	@diff --ignore-space-change native-locals.ref native-locals.log
	@$(LC) -m 1000 native-calls.led > native-calls.log
	@diff --ignore-space-change native-calls.ref native-calls.log
	@$(LC) -m 1000 native-arrays.led > native-arrays.log
	@diff --ignore-space-change native-arrays.ref native-arrays.log
	@$(LC) -m 1000 native-fields.led > native-fields.log
	@diff --ignore-space-change native-fields.ref native-fields.log
	@$(LC) -m 1000 native-interproc.led > native-interproc.log
	@diff --ignore-space-change native-interproc.ref native-interproc.log
	@$(LC) --clp -m 1000 clp-search.led > clp-search.log
	@diff --ignore-space-change clp-search.ref clp-search.log
	@$(LC) --clp -m 50000 clp-domains-test.led > clp-domains.log
	@diff --ignore-space-change clp-domains.ref clp-domains.log
	@$(LC) --clp -s 2000 -m 100000 clp-fd-test.led > clp-fd.log
	@diff --ignore-space-change clp-fd.ref clp-fd.log
	@$(LC) --clp -s 16000 -m 10000 clp-fd-compressed.led > clp-fd-compressed.log
	@diff --ignore-space-change clp-fd-compressed.ref clp-fd-compressed.log
	@$(LC) --clp -s 16000 -m 100000 clp-fd-schedule-search-test.led > clp-fd-schedule-search.log
	@diff --ignore-space-change clp-fd-schedule-search.ref clp-fd-schedule-search.log
	@$(LC) --clp -s 18000 -m 100000 clp-fd-flex-search-test.led > clp-fd-flex-search.log
	@diff --ignore-space-change clp-fd-flex-search.ref clp-fd-flex-search.log
	@$(LC) --clp -s 18000 -m 100000 clp-fd-sequence-search-test.led > clp-fd-sequence-search.log
	@diff --ignore-space-change clp-fd-sequence-search.ref clp-fd-sequence-search.log
	@$(LC) --clp -s 18000 -m 100000 clp-fd-seqprojection-test.led > clp-fd-seqprojection.log
	@diff --ignore-space-change clp-fd-seqprojection.ref clp-fd-seqprojection.log
	@$(LC) --clp -s 18000 -m 100000 clp-fd-seqchain-test.led > clp-fd-seqchain.log
	@diff --ignore-space-change clp-fd-seqchain.ref clp-fd-seqchain.log
	@$(LC) --clp -s 18000 -m 100000 clp-fd-partial-energy-test.led > clp-fd-partial-energy.log
	@diff --ignore-space-change clp-fd-partial-energy.ref clp-fd-partial-energy.log
	@$(LC) --clp -s 18000 -m 100000 clp-fd-large-energy-test.led > clp-fd-large-energy.log
	@diff --ignore-space-change clp-fd-large-energy.ref clp-fd-large-energy.log
	@$(LC) --clp -s 16000 -m 100000 clp-fd-schedule-interval-test.led > clp-fd-schedule-interval.log
	@diff --ignore-space-change clp-fd-schedule-interval.ref clp-fd-schedule-interval.log
	@$(LC) --clp -s 2000 -m 10000 clp-fd-queue.led > clp-fd-queue.log
	@diff --ignore-space-change clp-fd-queue.ref clp-fd-queue.log
	@$(LC) --clp -s 2000 -m 100000 clp-fd-global-test.led > clp-fd-global.log
	@diff --ignore-space-change clp-fd-global.ref clp-fd-global.log
	@$(LC) --clp -s 2000 -m 10000 clp-fd-global-gc.led > clp-fd-global-gc.log
	@diff --ignore-space-change clp-fd-global-gc.ref clp-fd-global-gc.log
	@$(LC) --clp -s 4000 -m 100000 clp-fd-expr-test.led > clp-fd-expr.log
	@diff --ignore-space-change clp-fd-expr.ref clp-fd-expr.log
	@$(LC) --clp -s 4000 -m 100000 clp-fd-advanced-test.led > clp-fd-advanced.log
	@diff --ignore-space-change clp-fd-advanced.ref clp-fd-advanced.log
	@$(LC) --clp -s 4000 -m 10000 clp-fd-advanced-gc.led > clp-fd-advanced-gc.log
	@diff --ignore-space-change clp-fd-advanced-gc.ref clp-fd-advanced-gc.log
	@$(LC) --clp -s 8000 -m 100000 clp-fd-graph-test.led > clp-fd-graph.log
	@diff --ignore-space-change clp-fd-graph.ref clp-fd-graph.log
	@$(LC) --clp -s 8000 -m 10000 clp-fd-graph-gc.led > clp-fd-graph-gc.log
	@diff --ignore-space-change clp-fd-graph-gc.ref clp-fd-graph-gc.log
	@$(LC) --clp -s 10000 -m 100000 clp-fd-propagation-test.led > clp-fd-propagation.log
	@diff --ignore-space-change clp-fd-propagation.ref clp-fd-propagation.log
	@$(LC) --clp -s 10000 -m 10000 clp-fd-propagation-gc.led > clp-fd-propagation-gc.log
	@diff --ignore-space-change clp-fd-propagation-gc.ref clp-fd-propagation-gc.log
	@$(LC) --clp -s 10000 -m 100000 clp-fd-flexible-test.led > clp-fd-flexible.log
	@diff --ignore-space-change clp-fd-flexible.ref clp-fd-flexible.log
	@$(LC) --clp -s 10000 -m 10000 clp-fd-flexible-gc.led > clp-fd-flexible-gc.log
	@diff --ignore-space-change clp-fd-flexible-gc.ref clp-fd-flexible-gc.log
	@$(LC) --clp -s 12000 -m 100000 clp-fd-resource-test.led > clp-fd-resource.log
	@diff --ignore-space-change clp-fd-resource.ref clp-fd-resource.log
	@$(LC) --clp -s 12000 -m 10000 clp-fd-resource-gc.led > clp-fd-resource-gc.log
	@diff --ignore-space-change clp-fd-resource-gc.ref clp-fd-resource-gc.log
	@$(LC) --clp -s 14000 -m 100000 clp-fd-incremental-test.led > clp-fd-incremental.log
	@diff --ignore-space-change clp-fd-incremental.ref clp-fd-incremental.log
	@$(LC) --clp -s 14000 -m 10000 clp-fd-incremental-gc.led > clp-fd-incremental-gc.log
	@diff --ignore-space-change clp-fd-incremental-gc.ref clp-fd-incremental-gc.log
	@$(LC) --clp -s 16000 -m 100000 clp-fd-sequence-test.led > clp-fd-sequence.log
	@diff --ignore-space-change clp-fd-sequence.ref clp-fd-sequence.log
	@$(LC) --clp -s 16000 -m 10000 clp-fd-sequence-gc.led > clp-fd-sequence-gc.log
	@diff --ignore-space-change clp-fd-sequence-gc.ref clp-fd-sequence-gc.log
	@$(LC) --clp -s 16000 -m 100000 clp-fd-ttef-test.led > clp-fd-ttef.log
	@diff --ignore-space-change clp-fd-ttef.ref clp-fd-ttef.log
	@$(LC) --clp -s 16000 -m 10000 clp-fd-ttef-gc.led > clp-fd-ttef-gc.log
	@diff --ignore-space-change clp-fd-ttef-gc.ref clp-fd-ttef-gc.log
	@$(LC) --clp -s 16000 -m 100000 clp-fd-large-schedule.led > clp-fd-large-schedule.log
	@diff --ignore-space-change clp-fd-large-schedule.ref clp-fd-large-schedule.log
	@$(LC) --clp -s 16000 -m 100000 clp-fd-jobshop.led > clp-fd-jobshop.log
	@diff --ignore-space-change clp-fd-jobshop.ref clp-fd-jobshop.log
	@$(LC) --clp -s 16000 -m 100000 clp-fd-vrptw.led > clp-fd-vrptw.log
	@diff --ignore-space-change clp-fd-vrptw.ref clp-fd-vrptw.log
	@$(LC) --clp -s 16000 -m 100000 clp-fd-seqvars-test.led > clp-fd-seqvars.log
	@diff --ignore-space-change clp-fd-seqvars.ref clp-fd-seqvars.log
	@$(LC) --clp -s 16000 -m 10000 clp-fd-seqvars-gc.led > clp-fd-seqvars-gc.log
	@diff --ignore-space-change clp-fd-seqvars-gc.ref clp-fd-seqvars-gc.log
	@$(LC) --clp -s 16000 -m 100000 clp-fd-vrptw-opt.led > clp-fd-vrptw-opt.log
	@diff --ignore-space-change clp-fd-vrptw-opt.ref clp-fd-vrptw-opt.log
	@$(LC) --clp -s 2000 -m 10000 clp-fd-gc.led > clp-fd-gc-result.log
	@diff --ignore-space-change clp-fd-gc.ref clp-fd-gc-result.log
	@$(LC) --clp -m 1000 clp-syntax.led > clp-syntax.log
	@diff --ignore-space-change clp-syntax.ref clp-syntax.log
	@$(LC) --clp -m 100000 clp-linear-test.led > clp-linear.log
	@diff --ignore-space-change clp-linear.ref clp-linear.log
	@$(LC) --clp -m 100000 clp-linear-opt-test.led > clp-linear-opt.log
	@diff --ignore-space-change clp-linear-opt.ref clp-linear-opt.log
	@$(LC) --clp -m 3000 clp-linear-gc.led > clp-linear-gc-result.log
	@diff --ignore-space-change clp-linear-gc.ref clp-linear-gc-result.log
	@$(LC) --clp -m 100000 clp-tree-test.led > clp-tree.log
	@diff --ignore-space-change clp-tree.ref clp-tree.log
	@$(LC) --clp -m 3000 clp-tree-gc.led > clp-tree-gc-result.log
	@diff --ignore-space-change clp-tree-gc.ref clp-tree-gc-result.log
	@$(LC) --clp -m 1000 clp-revised-class.led > clp-revised-class.log
	@diff --ignore-space-change clp-revised-class.ref clp-revised-class.log
	@$(LC) --clp -m 5000 clp-revised-enum.led > clp-revised-enum.log
	@diff --ignore-space-change clp-revised-enum.ref clp-revised-enum.log
	@$(LC) --clp -m 5000 clp-revised-enum-loops.led > clp-revised-enum-loops.log
	@diff --ignore-space-change clp-revised-enum-loops.ref clp-revised-enum-loops.log
	@$(LC) --clp -m 5000 clp-revised-enum-local.led > clp-revised-enum-local.log
	@diff --ignore-space-change clp-revised-enum-local.ref clp-revised-enum-local.log
	@$(LC) --clp -m 1500 clp-revised-class-local.led > clp-revised-class-local.log
	@diff --ignore-space-change clp-revised-class-local.ref clp-revised-class-local.log
	@$(LC) --clp -m 1500 clp-revised-type-order.led > clp-revised-type-order.log
	@diff --ignore-space-change clp-revised-type-order.ref clp-revised-type-order.log
	@$(LC) --clp -m 1500 clp-revised-method-members.led > clp-revised-method-members.log
	@diff --ignore-space-change clp-revised-method-members.ref clp-revised-method-members.log
	@$(LC) --clp -m 3000 clp-revised-generic-method-members.led > clp-revised-generic-method-members.log
	@diff --ignore-space-change clp-revised-generic-method-members.ref clp-revised-generic-method-members.log
	@$(LC) --clp -m 1500 clp-revised-function-variance.led > clp-revised-function-variance.log
	@diff --ignore-space-change clp-revised-function-variance.ref clp-revised-function-variance.log
	@$(LC) --clp -m 2000 clp-revised-array.led > clp-revised-array.log
	@diff --ignore-space-change clp-revised-array.ref clp-revised-array.log
	@$(LC) --clp -s 2000 -m 25000 clp-revised-queens.led > clp-revised-queens.log
	@diff --ignore-space-change clp-revised-queens.ref clp-revised-queens.log
	@$(LC) --clp -m 2000 clp-revised-shared.led > clp-revised-shared.log
	@diff --ignore-space-change clp-revised-shared.ref clp-revised-shared.log
	@$(LC) --clp -m 3000 clp-revised-generics.led > clp-revised-generics.log
	@diff --ignore-space-change clp-revised-generics.ref clp-revised-generics.log
	@$(LC) --clp -m 3000 clp-revised-reduce.led > clp-revised-reduce.log
	@diff --ignore-space-change clp-revised-reduce.ref clp-revised-reduce.log
	@$(LC) --clp -m 3000 clp-revised-aliases.led > clp-revised-aliases.log
	@diff --ignore-space-change clp-revised-aliases.ref clp-revised-aliases.log
	@$(LC) --clp -m 3000 clp-revised-polymorphism.led > clp-revised-polymorphism.log
	@diff --ignore-space-change clp-revised-polymorphism.ref clp-revised-polymorphism.log
	@$(LC) --clp -m 3000 clp-revised-method-functions.led > clp-revised-method-functions.log
	@diff --ignore-space-change clp-revised-method-functions.ref clp-revised-method-functions.log
	@$(LC) --clp -m 3000 clp-revised-method-coercion.led > clp-revised-method-coercion.log
	@diff --ignore-space-change clp-revised-method-coercion.ref clp-revised-method-coercion.log
	@$(LC) -m 1000 clp-legacy-method-selection.led > clp-legacy-method-selection.log
	@diff --ignore-space-change clp-legacy-method-selection.ref clp-legacy-method-selection.log
	@$(LC) --clp -m 1000 clp-legacy-method-selection.led > clp-legacy-method-selection-clp.log
	@diff --ignore-space-change clp-legacy-method-selection.ref clp-legacy-method-selection-clp.log
	@$(LC) --clp -m 3000 clp-revised-bounds.led > clp-revised-bounds.log
	@diff --ignore-space-change clp-revised-bounds.ref clp-revised-bounds.log
	@$(LC) --clp -m 3000 clp-revised-specificity.led > clp-revised-specificity.log
	@diff --ignore-space-change clp-revised-specificity.ref clp-revised-specificity.log
	@$(LC) --clp -m 3000 clp-revised-inference.led > clp-revised-inference.log
	@diff --ignore-space-change clp-revised-inference.ref clp-revised-inference.log
	@$(LC) --clp -m 3000 clp-revised-constructors.led > clp-revised-constructors.log
	@diff --ignore-space-change clp-revised-constructors.ref clp-revised-constructors.log
	@$(LC) --clp -m 3000 clp-revised-generic-arrays.led > clp-revised-generic-arrays.log
	@diff --ignore-space-change clp-revised-generic-arrays.ref clp-revised-generic-arrays.log
	@$(LC) --clp -m 3000 clp-revised-forward.led > clp-revised-forward.log
	@diff --ignore-space-change clp-revised-forward.ref clp-revised-forward.log
	@$(LC) --clp -m 5000 clp-revised-family.led > clp-revised-family.log
	@diff --ignore-space-change clp-revised-family.ref clp-revised-family.log
	@sh ./clp-errors.sh $(LC)
	@sh ./clp-array-errors.sh $(LC)
	@$(LC) --clp -m 1000 clp-revised-literals.led > clp-revised-literals.log
	@diff --ignore-space-change clp-revised-literals.ref clp-revised-literals.log
	@sh ./clp-literal-errors.sh $(WORD_BYTES) $(LC)

# Verify that the diagnostic run really collected and finished normally.
GC_LOG = gc-$(TARGET).log
.PHONY: gc-stress
gc-stress: $(OBJDIR)/lc$(EXE) std-collections-gc
	@LEDA_GC_STRESS=1 $(LC) -do -m 1000 amd64.led > $(GC_LOG) 2>&1 || { tail -60 $(GC_LOG); exit 1; }
	@grep -q '^execution ended normally$$' $(GC_LOG)
	@grep -q '^finished gc$$' $(GC_LOG)
	@LEDA_GC_STRESS=1 $(LC) --clp -do -m 1000 clp-search.led > clp-gc.log 2>&1
	@grep -q '^finished gc$$' clp-gc.log
	@grep -q '^execution ended normally$$' clp-gc.log
	@LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 $(LC) --clp -s 2000 -m 10000 clp-fd-queue.led > clp-fd-queue-stress.log
	@grep -q '^finished gc$$' clp-fd-queue-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-fd-queue-stress.log > clp-fd-queue-stress-result.log
	@grep -Ev '^$$' clp-fd-queue.ref > clp-fd-queue-stress-expected.log
	@diff --ignore-space-change clp-fd-queue-stress-expected.log clp-fd-queue-stress-result.log
	@LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 $(LC) --clp -s 16000 -m 10000 clp-fd-compressed.led > clp-fd-compressed-stress.log
	@grep -q '^finished gc$$' clp-fd-compressed-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-fd-compressed-stress.log > clp-fd-compressed-stress-result.log
	@grep -Ev '^$$' clp-fd-compressed.ref > clp-fd-compressed-stress-expected.log
	@diff --ignore-space-change clp-fd-compressed-stress-expected.log clp-fd-compressed-stress-result.log
	@LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 $(LC) --clp -s 16000 -m 100000 clp-fd-schedule-search-test.led > clp-fd-schedule-search-stress.log
	@grep -q '^finished gc$$' clp-fd-schedule-search-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-fd-schedule-search-stress.log > clp-fd-schedule-search-stress-result.log
	@grep -Ev '^$$' clp-fd-schedule-search.ref > clp-fd-schedule-search-stress-expected.log
	@diff --ignore-space-change clp-fd-schedule-search-stress-expected.log clp-fd-schedule-search-stress-result.log
	@LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 $(LC) --clp -s 18000 -m 100000 clp-fd-flex-search-test.led > clp-fd-flex-search-stress.log
	@grep -q '^finished gc$$' clp-fd-flex-search-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-fd-flex-search-stress.log > clp-fd-flex-search-stress-result.log
	@grep -Ev '^$$' clp-fd-flex-search.ref > clp-fd-flex-search-stress-expected.log
	@diff --ignore-space-change clp-fd-flex-search-stress-expected.log clp-fd-flex-search-stress-result.log
	@LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 $(LC) --clp -s 18000 -m 100000 clp-fd-sequence-search-test.led > clp-fd-sequence-search-stress.log
	@grep -q '^finished gc$$' clp-fd-sequence-search-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-fd-sequence-search-stress.log > clp-fd-sequence-search-stress-result.log
	@grep -Ev '^$$' clp-fd-sequence-search.ref > clp-fd-sequence-search-stress-expected.log
	@diff --ignore-space-change clp-fd-sequence-search-stress-expected.log clp-fd-sequence-search-stress-result.log
	@LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 $(LC) --clp -s 18000 -m 100000 clp-fd-seqprojection-test.led > clp-fd-seqprojection-stress.log
	@grep -q '^finished gc$$' clp-fd-seqprojection-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-fd-seqprojection-stress.log > clp-fd-seqprojection-stress-result.log
	@grep -Ev '^$$' clp-fd-seqprojection.ref > clp-fd-seqprojection-stress-expected.log
	@diff --ignore-space-change clp-fd-seqprojection-stress-expected.log clp-fd-seqprojection-stress-result.log
	@LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 $(LC) --clp -s 18000 -m 100000 clp-fd-seqchain-test.led > clp-fd-seqchain-stress.log
	@grep -q '^finished gc$$' clp-fd-seqchain-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-fd-seqchain-stress.log > clp-fd-seqchain-stress-result.log
	@grep -Ev '^$$' clp-fd-seqchain.ref > clp-fd-seqchain-stress-expected.log
	@diff --ignore-space-change clp-fd-seqchain-stress-expected.log clp-fd-seqchain-stress-result.log
	@LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 $(LC) --clp -s 18000 -m 100000 clp-fd-partial-energy-test.led > clp-fd-partial-energy-stress.log
	@grep -q '^finished gc$$' clp-fd-partial-energy-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-fd-partial-energy-stress.log > clp-fd-partial-energy-stress-result.log
	@grep -Ev '^$$' clp-fd-partial-energy.ref > clp-fd-partial-energy-stress-expected.log
	@diff --ignore-space-change clp-fd-partial-energy-stress-expected.log clp-fd-partial-energy-stress-result.log
	@LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 $(LC) --clp -s 18000 -m 100000 clp-fd-large-energy-test.led > clp-fd-large-energy-stress.log
	@grep -q '^finished gc$$' clp-fd-large-energy-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-fd-large-energy-stress.log > clp-fd-large-energy-stress-result.log
	@grep -Ev '^$$' clp-fd-large-energy.ref > clp-fd-large-energy-stress-expected.log
	@diff --ignore-space-change clp-fd-large-energy-stress-expected.log clp-fd-large-energy-stress-result.log
	@LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 $(LC) --clp -s 16000 -m 100000 clp-fd-schedule-interval-test.led > clp-fd-schedule-interval-stress.log
	@grep -q '^finished gc$$' clp-fd-schedule-interval-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-fd-schedule-interval-stress.log > clp-fd-schedule-interval-stress-result.log
	@grep -Ev '^$$' clp-fd-schedule-interval.ref > clp-fd-schedule-interval-stress-expected.log
	@diff --ignore-space-change clp-fd-schedule-interval-stress-expected.log clp-fd-schedule-interval-stress-result.log
	@LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 $(LC) --clp -s 2000 -m 10000 clp-fd-gc.led > clp-fd-stress.log 2>&1
	@grep -q '^finished gc$$' clp-fd-stress.log
	@sed -n '/^parse ok, starting execution$$/,$$p' clp-fd-stress.log | grep -E '^(parse ok, starting execution|[123] [123] [123]|solutions |restored |execution ended normally|unexpected)' > clp-fd-stress-result.log
	@grep -Ev '^$$' clp-fd-gc.ref > clp-fd-stress-expected.log
	@diff --ignore-space-change clp-fd-stress-expected.log clp-fd-stress-result.log
	@LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 $(LC) --clp -s 2000 -m 10000 clp-fd-global-gc.led > clp-fd-global-stress.log
	@grep -q '^finished gc$$' clp-fd-global-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-fd-global-stress.log > clp-fd-global-stress-result.log
	@grep -Ev '^$$' clp-fd-global-gc.ref > clp-fd-global-stress-expected.log
	@diff --ignore-space-change clp-fd-global-stress-expected.log clp-fd-global-stress-result.log
	@LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 $(LC) --clp -s 4000 -m 10000 clp-fd-advanced-gc.led > clp-fd-advanced-stress.log
	@grep -q '^finished gc$$' clp-fd-advanced-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-fd-advanced-stress.log > clp-fd-advanced-stress-result.log
	@grep -Ev '^$$' clp-fd-advanced-gc.ref > clp-fd-advanced-stress-expected.log
	@diff --ignore-space-change clp-fd-advanced-stress-expected.log clp-fd-advanced-stress-result.log
	@LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 $(LC) --clp -s 8000 -m 10000 clp-fd-graph-gc.led > clp-fd-graph-stress.log 2>&1
	@grep -q '^finished gc$$' clp-fd-graph-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-fd-graph-stress.log > clp-fd-graph-stress-result.log
	@grep -Ev '^$$' clp-fd-graph-gc.ref > clp-fd-graph-stress-expected.log
	@diff --ignore-space-change clp-fd-graph-stress-expected.log clp-fd-graph-stress-result.log
	@LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 $(LC) --clp -s 10000 -m 10000 clp-fd-propagation-gc.led > clp-fd-propagation-stress.log 2>&1
	@grep -q '^finished gc$$' clp-fd-propagation-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-fd-propagation-stress.log > clp-fd-propagation-stress-result.log
	@grep -Ev '^$$' clp-fd-propagation-gc.ref > clp-fd-propagation-stress-expected.log
	@diff --ignore-space-change clp-fd-propagation-stress-expected.log clp-fd-propagation-stress-result.log
	@LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 $(LC) --clp -s 10000 -m 10000 clp-fd-flexible-gc.led > clp-fd-flexible-stress.log 2>&1
	@grep -q '^finished gc$$' clp-fd-flexible-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-fd-flexible-stress.log > clp-fd-flexible-stress-result.log
	@grep -Ev '^$$' clp-fd-flexible-gc.ref > clp-fd-flexible-stress-expected.log
	@diff --ignore-space-change clp-fd-flexible-stress-expected.log clp-fd-flexible-stress-result.log
	@LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 $(LC) --clp -s 12000 -m 10000 clp-fd-resource-gc.led > clp-fd-resource-stress.log 2>&1
	@grep -q '^finished gc$$' clp-fd-resource-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-fd-resource-stress.log > clp-fd-resource-stress-result.log
	@grep -Ev '^$$' clp-fd-resource-gc.ref > clp-fd-resource-stress-expected.log
	@diff --ignore-space-change clp-fd-resource-stress-expected.log clp-fd-resource-stress-result.log
	@LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 $(LC) --clp -s 14000 -m 10000 clp-fd-incremental-gc.led > clp-fd-incremental-stress.log 2>&1
	@grep -q '^finished gc$$' clp-fd-incremental-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-fd-incremental-stress.log > clp-fd-incremental-stress-result.log
	@grep -Ev '^$$' clp-fd-incremental-gc.ref > clp-fd-incremental-stress-expected.log
	@diff --ignore-space-change clp-fd-incremental-stress-expected.log clp-fd-incremental-stress-result.log
	@LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 $(LC) --clp -s 16000 -m 10000 clp-fd-sequence-gc.led > clp-fd-sequence-stress.log 2>&1
	@grep -q '^finished gc$$' clp-fd-sequence-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-fd-sequence-stress.log > clp-fd-sequence-stress-result.log
	@grep -Ev '^$$' clp-fd-sequence-gc.ref > clp-fd-sequence-stress-expected.log
	@diff --ignore-space-change clp-fd-sequence-stress-expected.log clp-fd-sequence-stress-result.log
	@LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 $(LC) --clp -s 16000 -m 10000 clp-fd-seqvars-gc.led > clp-fd-seqvars-stress.log 2>&1
	@grep -q '^finished gc$$' clp-fd-seqvars-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-fd-seqvars-stress.log > clp-fd-seqvars-stress-result.log
	@grep -Ev '^$$' clp-fd-seqvars-gc.ref > clp-fd-seqvars-stress-expected.log
	@diff --ignore-space-change clp-fd-seqvars-stress-expected.log clp-fd-seqvars-stress-result.log
	@LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 $(LC) --clp -s 16000 -m 10000 clp-fd-ttef-gc.led > clp-fd-ttef-stress.log 2>&1
	@grep -q '^finished gc$$' clp-fd-ttef-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-fd-ttef-stress.log > clp-fd-ttef-stress-result.log
	@grep -Ev '^$$' clp-fd-ttef-gc.ref > clp-fd-ttef-stress-expected.log
	@diff --ignore-space-change clp-fd-ttef-stress-expected.log clp-fd-ttef-stress-result.log
	@LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 $(LC) --clp -m 3000 clp-linear-gc.led > clp-linear-stress.log 2>&1
	@grep -q '^finished gc$$' clp-linear-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-linear-stress.log > clp-linear-stress-result.log
	@grep -Ev '^$$' clp-linear-gc.ref > clp-linear-stress-expected.log
	@diff --ignore-space-change clp-linear-stress-expected.log clp-linear-stress-result.log
	@LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 $(LC) --clp -m 3000 clp-tree-gc.led > clp-tree-stress.log 2>&1
	@grep -q '^finished gc$$' clp-tree-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-tree-stress.log > clp-tree-stress-result.log
	@grep -Ev '^$$' clp-tree-gc.ref > clp-tree-stress-expected.log
	@diff --ignore-space-change clp-tree-stress-expected.log clp-tree-stress-result.log
	@LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 $(LC) --clp -m 5000 clp-revised-enum.led > clp-revised-enum-stress.log
	@grep -q '^finished gc$$' clp-revised-enum-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-revised-enum-stress.log > clp-revised-enum-stress-result.log
	@grep -Ev '^$$' clp-revised-enum.ref > clp-revised-enum-stress-expected.log
	@diff --ignore-space-change clp-revised-enum-stress-expected.log clp-revised-enum-stress-result.log
	@LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 $(LC) --clp -m 5000 clp-revised-enum-loops.led > clp-revised-enum-loops-stress.log
	@grep -q '^finished gc$$' clp-revised-enum-loops-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-revised-enum-loops-stress.log > clp-revised-enum-loops-stress-result.log
	@grep -Ev '^$$' clp-revised-enum-loops.ref > clp-revised-enum-loops-stress-expected.log
	@diff --ignore-space-change clp-revised-enum-loops-stress-expected.log clp-revised-enum-loops-stress-result.log
	@LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 $(LC) --clp -m 5000 clp-revised-enum-local.led > clp-revised-enum-local-stress.log
	@grep -q '^finished gc$$' clp-revised-enum-local-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-revised-enum-local-stress.log > clp-revised-enum-local-stress-result.log
	@grep -Ev '^$$' clp-revised-enum-local.ref > clp-revised-enum-local-stress-expected.log
	@diff --ignore-space-change clp-revised-enum-local-stress-expected.log clp-revised-enum-local-stress-result.log
	@LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 $(LC) --clp -m 1500 clp-revised-class-local.led > clp-revised-class-local-stress.log
	@grep -q '^finished gc$$' clp-revised-class-local-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-revised-class-local-stress.log > clp-revised-class-local-stress-result.log
	@grep -Ev '^$$' clp-revised-class-local.ref > clp-revised-class-local-stress-expected.log
	@diff --ignore-space-change clp-revised-class-local-stress-expected.log clp-revised-class-local-stress-result.log
	@LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 $(LC) --clp -m 1500 clp-revised-type-order.led > clp-revised-type-order-stress.log
	@grep -q '^finished gc$$' clp-revised-type-order-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-revised-type-order-stress.log > clp-revised-type-order-stress-result.log
	@grep -Ev '^$$' clp-revised-type-order.ref > clp-revised-type-order-stress-expected.log
	@diff --ignore-space-change clp-revised-type-order-stress-expected.log clp-revised-type-order-stress-result.log
	@LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 $(LC) --clp -m 1500 clp-revised-method-members.led > clp-revised-method-members-stress.log
	@grep -q '^finished gc$$' clp-revised-method-members-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-revised-method-members-stress.log > clp-revised-method-members-stress-result.log
	@grep -Ev '^$$' clp-revised-method-members.ref > clp-revised-method-members-stress-expected.log
	@diff --ignore-space-change clp-revised-method-members-stress-expected.log clp-revised-method-members-stress-result.log
	@LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 $(LC) --clp -m 3000 clp-revised-generic-method-members.led > clp-revised-generic-method-members-stress.log
	@grep -q '^finished gc$$' clp-revised-generic-method-members-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-revised-generic-method-members-stress.log > clp-revised-generic-method-members-stress-result.log
	@grep -Ev '^$$' clp-revised-generic-method-members.ref > clp-revised-generic-method-members-stress-expected.log
	@diff --ignore-space-change clp-revised-generic-method-members-stress-expected.log clp-revised-generic-method-members-stress-result.log
	@LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 $(LC) --clp -m 1000 clp-revised-literals.led > clp-revised-literals-stress.log 2>&1
	@grep -q '^finished gc$$' clp-revised-literals-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-revised-literals-stress.log > clp-revised-literals-stress-result.log
	@grep -Ev '^$$' clp-revised-literals.ref > clp-revised-literals-stress-expected.log
	@diff --ignore-space-change clp-revised-literals-stress-expected.log clp-revised-literals-stress-result.log
	@LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 $(LC) --clp -m 2000 clp-revised-array.led > clp-revised-array-stress.log
	@grep -q '^finished gc$$' clp-revised-array-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-revised-array-stress.log > clp-revised-array-stress-result.log
	@grep -Ev '^$$' clp-revised-array.ref > clp-revised-array-stress-expected.log
	@diff --ignore-space-change clp-revised-array-stress-expected.log clp-revised-array-stress-result.log
	@LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 $(LC) --clp -m 2000 clp-revised-shared.led > clp-revised-shared-stress.log
	@grep -q '^finished gc$$' clp-revised-shared-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-revised-shared-stress.log > clp-revised-shared-stress-result.log
	@grep -Ev '^$$' clp-revised-shared.ref > clp-revised-shared-stress-expected.log
	@diff --ignore-space-change clp-revised-shared-stress-expected.log clp-revised-shared-stress-result.log
	@LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 $(LC) --clp -m 3000 clp-revised-generics.led > clp-revised-generics-stress.log
	@grep -q '^finished gc$$' clp-revised-generics-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-revised-generics-stress.log > clp-revised-generics-stress-result.log
	@grep -Ev '^$$' clp-revised-generics.ref > clp-revised-generics-stress-expected.log
	@diff --ignore-space-change clp-revised-generics-stress-expected.log clp-revised-generics-stress-result.log
	@LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 $(LC) --clp -m 3000 clp-revised-reduce.led > clp-revised-reduce-stress.log
	@grep -q '^finished gc$$' clp-revised-reduce-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-revised-reduce-stress.log > clp-revised-reduce-stress-result.log
	@grep -Ev '^$$' clp-revised-reduce.ref > clp-revised-reduce-stress-expected.log
	@diff --ignore-space-change clp-revised-reduce-stress-expected.log clp-revised-reduce-stress-result.log
	@LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 $(LC) --clp -m 3000 clp-revised-aliases.led > clp-revised-aliases-stress.log
	@grep -q '^finished gc$$' clp-revised-aliases-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-revised-aliases-stress.log > clp-revised-aliases-stress-result.log
	@grep -Ev '^$$' clp-revised-aliases.ref > clp-revised-aliases-stress-expected.log
	@diff --ignore-space-change clp-revised-aliases-stress-expected.log clp-revised-aliases-stress-result.log
	@LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 $(LC) --clp -m 3000 clp-revised-polymorphism.led > clp-revised-polymorphism-stress.log
	@grep -q '^finished gc$$' clp-revised-polymorphism-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-revised-polymorphism-stress.log > clp-revised-polymorphism-stress-result.log
	@grep -Ev '^$$' clp-revised-polymorphism.ref > clp-revised-polymorphism-stress-expected.log
	@diff --ignore-space-change clp-revised-polymorphism-stress-expected.log clp-revised-polymorphism-stress-result.log
	@LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 $(LC) --clp -m 3000 clp-revised-method-functions.led > clp-revised-method-functions-stress.log
	@grep -q '^finished gc$$' clp-revised-method-functions-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-revised-method-functions-stress.log > clp-revised-method-functions-stress-result.log
	@grep -Ev '^$$' clp-revised-method-functions.ref > clp-revised-method-functions-stress-expected.log
	@diff --ignore-space-change clp-revised-method-functions-stress-expected.log clp-revised-method-functions-stress-result.log
	@LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 $(LC) --clp -m 3000 clp-revised-method-coercion.led > clp-revised-method-coercion-stress.log
	@grep -q '^finished gc$$' clp-revised-method-coercion-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-revised-method-coercion-stress.log > clp-revised-method-coercion-stress-result.log
	@grep -Ev '^$$' clp-revised-method-coercion.ref > clp-revised-method-coercion-stress-expected.log
	@diff --ignore-space-change clp-revised-method-coercion-stress-expected.log clp-revised-method-coercion-stress-result.log
	@LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 $(LC) -m 1000 clp-legacy-method-selection.led > clp-legacy-method-selection-stress.log
	@grep -q '^finished gc$$' clp-legacy-method-selection-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-legacy-method-selection-stress.log > clp-legacy-method-selection-stress-result.log
	@grep -Ev '^$$' clp-legacy-method-selection.ref > clp-legacy-method-selection-stress-expected.log
	@diff --ignore-space-change clp-legacy-method-selection-stress-expected.log clp-legacy-method-selection-stress-result.log
	@LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 $(LC) --clp -m 1000 clp-legacy-method-selection.led > clp-legacy-method-selection-clp-stress.log
	@grep -q '^finished gc$$' clp-legacy-method-selection-clp-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-legacy-method-selection-clp-stress.log > clp-legacy-method-selection-clp-stress-result.log
	@grep -Ev '^$$' clp-legacy-method-selection.ref > clp-legacy-method-selection-clp-stress-expected.log
	@diff --ignore-space-change clp-legacy-method-selection-clp-stress-expected.log clp-legacy-method-selection-clp-stress-result.log
	@LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 $(LC) --clp -m 3000 clp-revised-bounds.led > clp-revised-bounds-stress.log
	@grep -q '^finished gc$$' clp-revised-bounds-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-revised-bounds-stress.log > clp-revised-bounds-stress-result.log
	@grep -Ev '^$$' clp-revised-bounds.ref > clp-revised-bounds-stress-expected.log
	@diff --ignore-space-change clp-revised-bounds-stress-expected.log clp-revised-bounds-stress-result.log
	@LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 $(LC) --clp -m 3000 clp-revised-specificity.led > clp-revised-specificity-stress.log
	@grep -q '^finished gc$$' clp-revised-specificity-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-revised-specificity-stress.log > clp-revised-specificity-stress-result.log
	@grep -Ev '^$$' clp-revised-specificity.ref > clp-revised-specificity-stress-expected.log
	@diff --ignore-space-change clp-revised-specificity-stress-expected.log clp-revised-specificity-stress-result.log
	@LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 $(LC) --clp -m 3000 clp-revised-inference.led > clp-revised-inference-stress.log
	@grep -q '^finished gc$$' clp-revised-inference-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-revised-inference-stress.log > clp-revised-inference-stress-result.log
	@grep -Ev '^$$' clp-revised-inference.ref > clp-revised-inference-stress-expected.log
	@diff --ignore-space-change clp-revised-inference-stress-expected.log clp-revised-inference-stress-result.log
	@LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 $(LC) --clp -m 3000 clp-revised-constructors.led > clp-revised-constructors-stress.log
	@grep -q '^finished gc$$' clp-revised-constructors-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-revised-constructors-stress.log > clp-revised-constructors-stress-result.log
	@grep -Ev '^$$' clp-revised-constructors.ref > clp-revised-constructors-stress-expected.log
	@diff --ignore-space-change clp-revised-constructors-stress-expected.log clp-revised-constructors-stress-result.log
	@LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 $(LC) --clp -m 3000 clp-revised-generic-arrays.led > clp-revised-generic-arrays-stress.log
	@grep -q '^finished gc$$' clp-revised-generic-arrays-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-revised-generic-arrays-stress.log > clp-revised-generic-arrays-stress-result.log
	@grep -Ev '^$$' clp-revised-generic-arrays.ref > clp-revised-generic-arrays-stress-expected.log
	@diff --ignore-space-change clp-revised-generic-arrays-stress-expected.log clp-revised-generic-arrays-stress-result.log
	@LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 $(LC) --clp -m 3000 clp-revised-forward.led > clp-revised-forward-stress.log
	@grep -q '^finished gc$$' clp-revised-forward-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-revised-forward-stress.log > clp-revised-forward-stress-result.log
	@grep -Ev '^$$' clp-revised-forward.ref > clp-revised-forward-stress-expected.log
	@diff --ignore-space-change clp-revised-forward-stress-expected.log clp-revised-forward-stress-result.log
	@LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 $(LC) --clp -m 5000 clp-revised-family.led > clp-revised-family-stress.log
	@grep -q '^finished gc$$' clp-revised-family-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-revised-family-stress.log > clp-revised-family-stress-result.log
	@grep -Ev '^$$' clp-revised-family.ref > clp-revised-family-stress-expected.log
	@diff --ignore-space-change clp-revised-family-stress-expected.log clp-revised-family-stress-result.log
	@echo "GC stress: `grep -c '^finished gc$$' $(GC_LOG)` completed collections; PASS ($(GC_LOG))"

TOCLEAN = log amd64.log gc-opt.log gc-debug.log gc-sanitize.log

###-----------------------------------------------------------------------------
### Include the build rules
###-----------------------------------------------------------------------------
include $(P_DIR)/Make/Makefile.build

###-----------------------------------------------------------------------------

# Reuse the interpreter suite and reference outputs, including input redirection.
NATIVE_ENV = LEDA_LC="$(OBJDIR)/lc$(EXE)" LEDA_RUNNER="$(RUNNER)" LEDA_CC="$(CC)" LEDA_CFLAGS="$(CFLAGS)" LEDA_LDFLAGS="$(LDFLAGS) $(GC_LDLIBS) $(DB_LDLIBS) $(NET_LDLIBS)" LEDA_EXE="$(EXE)" LEDA_RUNTIME="$(OBJDIR)/libleda.a"
.PHONY: native-regression
native-regression:
	$(CC) $(CFLAGS) -I../Src native-gc-runtime.c $(OBJDIR)/libleda.a $(LDFLAGS) $(GC_LDLIBS) $(DB_LDLIBS) $(NET_LDLIBS) -o $(OBJDIR)/native-gc-runtime$(EXE)
	$(RUNNER) $(OBJDIR)/native-gc-runtime$(EXE)
	$(CC) $(CFLAGS) -I../Src native-string-runtime.c $(OBJDIR)/libleda.a $(LDFLAGS) $(GC_LDLIBS) $(DB_LDLIBS) $(NET_LDLIBS) -o $(OBJDIR)/native-string-runtime$(EXE)
	@sh ./native-string-primitives.sh $(RUNNER) $(OBJDIR)/native-string-runtime$(EXE)
	@sh ./native-real-bits.sh $(WORD_BYTES) $(RUNNER) $(OBJDIR)/lc$(EXE) -I../Lib
	@sh ./native-unbox.sh $(RUNNER) $(OBJDIR)/lc$(EXE) -I../Lib
	@sh ./native-locals.sh $(RUNNER) $(OBJDIR)/lc$(EXE) -I../Lib
	@sh ./native-calls.sh $(RUNNER) $(OBJDIR)/lc$(EXE) -I../Lib
	@sh ./native-arrays.sh $(RUNNER) $(OBJDIR)/lc$(EXE) -I../Lib
	@sh ./native-fields.sh $(RUNNER) $(OBJDIR)/lc$(EXE) -I../Lib
	@sh ./native-interproc.sh $(RUNNER) $(OBJDIR)/lc$(EXE) -I../Lib
	$(CC) $(CFLAGS) -I../Src native-array-storage.c $(OBJDIR)/libleda.a $(LDFLAGS) $(GC_LDLIBS) $(DB_LDLIBS) $(NET_LDLIBS) -o $(OBJDIR)/native-array-storage$(EXE)
	$(RUNNER) $(OBJDIR)/native-array-storage$(EXE)
	$(CC) $(CFLAGS) -I../Src native-field-storage.c $(OBJDIR)/libleda.a $(LDFLAGS) $(GC_LDLIBS) $(DB_LDLIBS) $(NET_LDLIBS) -o $(OBJDIR)/native-field-storage$(EXE)
	$(RUNNER) $(OBJDIR)/native-field-storage$(EXE)
	$(CC) $(CFLAGS) -I../Src native-interproc-runtime.c $(OBJDIR)/libleda.a $(LDFLAGS) $(GC_LDLIBS) $(DB_LDLIBS) $(NET_LDLIBS) -o $(OBJDIR)/native-interproc-runtime$(EXE)
	$(RUNNER) $(OBJDIR)/native-interproc-runtime$(EXE)
	$(NATIVE_ENV) $(MAKE) regression LC="sh ./native-run.sh"
	$(NATIVE_ENV) $(MAKE) std-collections-gc LC="sh ./native-run.sh"
	$(NATIVE_ENV) sh ./native-run.sh -m 1000 native-semantics.led > native-semantics.log
	diff --ignore-space-change native-semantics.ref native-semantics.log
	$(NATIVE_ENV) LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 sh ./native-run.sh -m 1000 amd64.led > native-gc.log
	grep -q '^finished gc$$' native-gc.log
	grep -q '^execution ended normally$$' native-gc.log
	$(NATIVE_ENV) LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 sh ./native-run.sh -m 1000 native-calls.led > native-calls-gc.log
	grep -q '^finished gc$$' native-calls-gc.log
	grep -q '^execution ended normally$$' native-calls-gc.log
	$(NATIVE_ENV) LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 sh ./native-run.sh -m 1000 native-arrays.led > native-arrays-gc.log
	grep -q '^finished gc$$' native-arrays-gc.log
	grep -q '^execution ended normally$$' native-arrays-gc.log
	$(NATIVE_ENV) LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 sh ./native-run.sh -m 1000 native-fields.led > native-fields-gc.log
	grep -q '^finished gc$$' native-fields-gc.log
	grep -q '^execution ended normally$$' native-fields-gc.log
	$(NATIVE_ENV) sh ./native-run.sh -m 1000 native-interproc-deep.led > native-interproc-deep.log
	diff --ignore-space-change native-interproc-deep.ref native-interproc-deep.log
	$(NATIVE_ENV) LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 sh ./native-run.sh -m 1000 native-interproc-deep.led > native-interproc-gc.log
	grep -q '^finished gc$$' native-interproc-gc.log
	grep -q '^execution ended normally$$' native-interproc-gc.log
	$(NATIVE_ENV) LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 sh ./native-run.sh --clp -m 1000 clp-search.led > clp-gc.log
	grep -q '^finished gc$$' clp-gc.log
	grep -q '^execution ended normally$$' clp-gc.log
	$(NATIVE_ENV) LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 sh ./native-run.sh --clp -s 2000 -m 10000 clp-fd-queue.led > clp-fd-queue-stress.log
	@grep -q '^finished gc$$' clp-fd-queue-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-fd-queue-stress.log > clp-fd-queue-stress-result.log
	@grep -Ev '^$$' clp-fd-queue.ref > clp-fd-queue-stress-expected.log
	@diff --ignore-space-change clp-fd-queue-stress-expected.log clp-fd-queue-stress-result.log
	$(NATIVE_ENV) LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 sh ./native-run.sh --clp -s 16000 -m 10000 clp-fd-compressed.led > clp-fd-compressed-stress.log
	@grep -q '^finished gc$$' clp-fd-compressed-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-fd-compressed-stress.log > clp-fd-compressed-stress-result.log
	@grep -Ev '^$$' clp-fd-compressed.ref > clp-fd-compressed-stress-expected.log
	@diff --ignore-space-change clp-fd-compressed-stress-expected.log clp-fd-compressed-stress-result.log
	$(NATIVE_ENV) LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 sh ./native-run.sh --clp -s 16000 -m 100000 clp-fd-schedule-search-test.led > clp-fd-schedule-search-stress.log
	@grep -q '^finished gc$$' clp-fd-schedule-search-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-fd-schedule-search-stress.log > clp-fd-schedule-search-stress-result.log
	@grep -Ev '^$$' clp-fd-schedule-search.ref > clp-fd-schedule-search-stress-expected.log
	@diff --ignore-space-change clp-fd-schedule-search-stress-expected.log clp-fd-schedule-search-stress-result.log
	$(NATIVE_ENV) LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 sh ./native-run.sh --clp -s 18000 -m 100000 clp-fd-flex-search-test.led > clp-fd-flex-search-stress.log
	@grep -q '^finished gc$$' clp-fd-flex-search-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-fd-flex-search-stress.log > clp-fd-flex-search-stress-result.log
	@grep -Ev '^$$' clp-fd-flex-search.ref > clp-fd-flex-search-stress-expected.log
	@diff --ignore-space-change clp-fd-flex-search-stress-expected.log clp-fd-flex-search-stress-result.log
	$(NATIVE_ENV) LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 sh ./native-run.sh --clp -s 18000 -m 100000 clp-fd-sequence-search-test.led > clp-fd-sequence-search-stress.log
	@grep -q '^finished gc$$' clp-fd-sequence-search-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-fd-sequence-search-stress.log > clp-fd-sequence-search-stress-result.log
	@grep -Ev '^$$' clp-fd-sequence-search.ref > clp-fd-sequence-search-stress-expected.log
	@diff --ignore-space-change clp-fd-sequence-search-stress-expected.log clp-fd-sequence-search-stress-result.log
	$(NATIVE_ENV) LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 sh ./native-run.sh --clp -s 18000 -m 100000 clp-fd-seqprojection-test.led > clp-fd-seqprojection-stress.log
	@grep -q '^finished gc$$' clp-fd-seqprojection-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-fd-seqprojection-stress.log > clp-fd-seqprojection-stress-result.log
	@grep -Ev '^$$' clp-fd-seqprojection.ref > clp-fd-seqprojection-stress-expected.log
	@diff --ignore-space-change clp-fd-seqprojection-stress-expected.log clp-fd-seqprojection-stress-result.log
	$(NATIVE_ENV) LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 sh ./native-run.sh --clp -s 18000 -m 100000 clp-fd-seqchain-test.led > clp-fd-seqchain-stress.log
	@grep -q '^finished gc$$' clp-fd-seqchain-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-fd-seqchain-stress.log > clp-fd-seqchain-stress-result.log
	@grep -Ev '^$$' clp-fd-seqchain.ref > clp-fd-seqchain-stress-expected.log
	@diff --ignore-space-change clp-fd-seqchain-stress-expected.log clp-fd-seqchain-stress-result.log
	$(NATIVE_ENV) LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 sh ./native-run.sh --clp -s 18000 -m 100000 clp-fd-partial-energy-test.led > clp-fd-partial-energy-stress.log
	@grep -q '^finished gc$$' clp-fd-partial-energy-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-fd-partial-energy-stress.log > clp-fd-partial-energy-stress-result.log
	@grep -Ev '^$$' clp-fd-partial-energy.ref > clp-fd-partial-energy-stress-expected.log
	@diff --ignore-space-change clp-fd-partial-energy-stress-expected.log clp-fd-partial-energy-stress-result.log
	$(NATIVE_ENV) LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 sh ./native-run.sh --clp -s 18000 -m 100000 clp-fd-large-energy-test.led > clp-fd-large-energy-stress.log
	@grep -q '^finished gc$$' clp-fd-large-energy-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-fd-large-energy-stress.log > clp-fd-large-energy-stress-result.log
	@grep -Ev '^$$' clp-fd-large-energy.ref > clp-fd-large-energy-stress-expected.log
	@diff --ignore-space-change clp-fd-large-energy-stress-expected.log clp-fd-large-energy-stress-result.log
	$(NATIVE_ENV) LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 sh ./native-run.sh --clp -s 16000 -m 100000 clp-fd-schedule-interval-test.led > clp-fd-schedule-interval-stress.log
	@grep -q '^finished gc$$' clp-fd-schedule-interval-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-fd-schedule-interval-stress.log > clp-fd-schedule-interval-stress-result.log
	@grep -Ev '^$$' clp-fd-schedule-interval.ref > clp-fd-schedule-interval-stress-expected.log
	@diff --ignore-space-change clp-fd-schedule-interval-stress-expected.log clp-fd-schedule-interval-stress-result.log
	$(NATIVE_ENV) LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 sh ./native-run.sh --clp -s 2000 -m 10000 clp-fd-gc.led > clp-fd-stress.log
	grep -q '^finished gc$$' clp-fd-stress.log
	@sed -n '/^parse ok, starting execution$$/,$$p' clp-fd-stress.log | grep -E '^(parse ok, starting execution|[123] [123] [123]|solutions |restored |execution ended normally|unexpected)' > clp-fd-stress-result.log
	@grep -Ev '^$$' clp-fd-gc.ref > clp-fd-stress-expected.log
	@diff --ignore-space-change clp-fd-stress-expected.log clp-fd-stress-result.log
	$(NATIVE_ENV) LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 sh ./native-run.sh --clp -s 2000 -m 10000 clp-fd-global-gc.led > clp-fd-global-stress.log
	@grep -q '^finished gc$$' clp-fd-global-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-fd-global-stress.log > clp-fd-global-stress-result.log
	@grep -Ev '^$$' clp-fd-global-gc.ref > clp-fd-global-stress-expected.log
	@diff --ignore-space-change clp-fd-global-stress-expected.log clp-fd-global-stress-result.log
	$(NATIVE_ENV) LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 sh ./native-run.sh --clp -s 4000 -m 10000 clp-fd-advanced-gc.led > clp-fd-advanced-stress.log
	@grep -q '^finished gc$$' clp-fd-advanced-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-fd-advanced-stress.log > clp-fd-advanced-stress-result.log
	@grep -Ev '^$$' clp-fd-advanced-gc.ref > clp-fd-advanced-stress-expected.log
	@diff --ignore-space-change clp-fd-advanced-stress-expected.log clp-fd-advanced-stress-result.log
	$(NATIVE_ENV) LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 sh ./native-run.sh --clp -s 8000 -m 10000 clp-fd-graph-gc.led > clp-fd-graph-stress.log
	@grep -q '^finished gc$$' clp-fd-graph-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-fd-graph-stress.log > clp-fd-graph-stress-result.log
	@grep -Ev '^$$' clp-fd-graph-gc.ref > clp-fd-graph-stress-expected.log
	@diff --ignore-space-change clp-fd-graph-stress-expected.log clp-fd-graph-stress-result.log
	$(NATIVE_ENV) LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 sh ./native-run.sh --clp -s 10000 -m 10000 clp-fd-propagation-gc.led > clp-fd-propagation-stress.log
	@grep -q '^finished gc$$' clp-fd-propagation-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-fd-propagation-stress.log > clp-fd-propagation-stress-result.log
	@grep -Ev '^$$' clp-fd-propagation-gc.ref > clp-fd-propagation-stress-expected.log
	@diff --ignore-space-change clp-fd-propagation-stress-expected.log clp-fd-propagation-stress-result.log
	$(NATIVE_ENV) LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 sh ./native-run.sh --clp -s 10000 -m 10000 clp-fd-flexible-gc.led > clp-fd-flexible-stress.log
	@grep -q '^finished gc$$' clp-fd-flexible-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-fd-flexible-stress.log > clp-fd-flexible-stress-result.log
	@grep -Ev '^$$' clp-fd-flexible-gc.ref > clp-fd-flexible-stress-expected.log
	@diff --ignore-space-change clp-fd-flexible-stress-expected.log clp-fd-flexible-stress-result.log
	$(NATIVE_ENV) LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 sh ./native-run.sh --clp -s 12000 -m 10000 clp-fd-resource-gc.led > clp-fd-resource-stress.log
	@grep -q '^finished gc$$' clp-fd-resource-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-fd-resource-stress.log > clp-fd-resource-stress-result.log
	@grep -Ev '^$$' clp-fd-resource-gc.ref > clp-fd-resource-stress-expected.log
	@diff --ignore-space-change clp-fd-resource-stress-expected.log clp-fd-resource-stress-result.log
	$(NATIVE_ENV) LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 sh ./native-run.sh --clp -s 14000 -m 10000 clp-fd-incremental-gc.led > clp-fd-incremental-stress.log
	@grep -q '^finished gc$$' clp-fd-incremental-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-fd-incremental-stress.log > clp-fd-incremental-stress-result.log
	@grep -Ev '^$$' clp-fd-incremental-gc.ref > clp-fd-incremental-stress-expected.log
	@diff --ignore-space-change clp-fd-incremental-stress-expected.log clp-fd-incremental-stress-result.log
	$(NATIVE_ENV) LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 sh ./native-run.sh --clp -s 16000 -m 10000 clp-fd-sequence-gc.led > clp-fd-sequence-stress.log
	@grep -q '^finished gc$$' clp-fd-sequence-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-fd-sequence-stress.log > clp-fd-sequence-stress-result.log
	@grep -Ev '^$$' clp-fd-sequence-gc.ref > clp-fd-sequence-stress-expected.log
	@diff --ignore-space-change clp-fd-sequence-stress-expected.log clp-fd-sequence-stress-result.log
	$(NATIVE_ENV) LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 sh ./native-run.sh --clp -s 16000 -m 10000 clp-fd-seqvars-gc.led > clp-fd-seqvars-stress.log
	@grep -q '^finished gc$$' clp-fd-seqvars-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-fd-seqvars-stress.log > clp-fd-seqvars-stress-result.log
	@grep -Ev '^$$' clp-fd-seqvars-gc.ref > clp-fd-seqvars-stress-expected.log
	@diff --ignore-space-change clp-fd-seqvars-stress-expected.log clp-fd-seqvars-stress-result.log
	$(NATIVE_ENV) LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 sh ./native-run.sh --clp -s 16000 -m 10000 clp-fd-ttef-gc.led > clp-fd-ttef-stress.log
	@grep -q '^finished gc$$' clp-fd-ttef-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-fd-ttef-stress.log > clp-fd-ttef-stress-result.log
	@grep -Ev '^$$' clp-fd-ttef-gc.ref > clp-fd-ttef-stress-expected.log
	@diff --ignore-space-change clp-fd-ttef-stress-expected.log clp-fd-ttef-stress-result.log
	$(NATIVE_ENV) LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 sh ./native-run.sh --clp -m 3000 clp-linear-gc.led > clp-linear-stress.log
	@grep -q '^finished gc$$' clp-linear-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-linear-stress.log > clp-linear-stress-result.log
	@grep -Ev '^$$' clp-linear-gc.ref > clp-linear-stress-expected.log
	@diff --ignore-space-change clp-linear-stress-expected.log clp-linear-stress-result.log
	$(NATIVE_ENV) LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 sh ./native-run.sh --clp -m 3000 clp-tree-gc.led > clp-tree-stress.log
	@grep -q '^finished gc$$' clp-tree-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-tree-stress.log > clp-tree-stress-result.log
	@grep -Ev '^$$' clp-tree-gc.ref > clp-tree-stress-expected.log
	@diff --ignore-space-change clp-tree-stress-expected.log clp-tree-stress-result.log
	@LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 $(NATIVE_ENV) sh ./native-run.sh --clp -m 5000 clp-revised-enum.led > clp-revised-enum-stress.log
	@grep -q '^finished gc$$' clp-revised-enum-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-revised-enum-stress.log > clp-revised-enum-stress-result.log
	@grep -Ev '^$$' clp-revised-enum.ref > clp-revised-enum-stress-expected.log
	@diff --ignore-space-change clp-revised-enum-stress-expected.log clp-revised-enum-stress-result.log
	@LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 $(NATIVE_ENV) sh ./native-run.sh --clp -m 5000 clp-revised-enum-loops.led > clp-revised-enum-loops-stress.log
	@grep -q '^finished gc$$' clp-revised-enum-loops-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-revised-enum-loops-stress.log > clp-revised-enum-loops-stress-result.log
	@grep -Ev '^$$' clp-revised-enum-loops.ref > clp-revised-enum-loops-stress-expected.log
	@diff --ignore-space-change clp-revised-enum-loops-stress-expected.log clp-revised-enum-loops-stress-result.log
	@LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 $(NATIVE_ENV) sh ./native-run.sh --clp -m 5000 clp-revised-enum-local.led > clp-revised-enum-local-stress.log
	@grep -q '^finished gc$$' clp-revised-enum-local-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-revised-enum-local-stress.log > clp-revised-enum-local-stress-result.log
	@grep -Ev '^$$' clp-revised-enum-local.ref > clp-revised-enum-local-stress-expected.log
	@diff --ignore-space-change clp-revised-enum-local-stress-expected.log clp-revised-enum-local-stress-result.log
	@LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 $(NATIVE_ENV) sh ./native-run.sh --clp -m 1500 clp-revised-class-local.led > clp-revised-class-local-stress.log
	@grep -q '^finished gc$$' clp-revised-class-local-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-revised-class-local-stress.log > clp-revised-class-local-stress-result.log
	@grep -Ev '^$$' clp-revised-class-local.ref > clp-revised-class-local-stress-expected.log
	@diff --ignore-space-change clp-revised-class-local-stress-expected.log clp-revised-class-local-stress-result.log
	@LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 $(NATIVE_ENV) sh ./native-run.sh --clp -m 1500 clp-revised-type-order.led > clp-revised-type-order-stress.log
	@grep -q '^finished gc$$' clp-revised-type-order-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-revised-type-order-stress.log > clp-revised-type-order-stress-result.log
	@grep -Ev '^$$' clp-revised-type-order.ref > clp-revised-type-order-stress-expected.log
	@diff --ignore-space-change clp-revised-type-order-stress-expected.log clp-revised-type-order-stress-result.log
	@LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 $(NATIVE_ENV) sh ./native-run.sh --clp -m 1500 clp-revised-method-members.led > clp-revised-method-members-stress.log
	@grep -q '^finished gc$$' clp-revised-method-members-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-revised-method-members-stress.log > clp-revised-method-members-stress-result.log
	@grep -Ev '^$$' clp-revised-method-members.ref > clp-revised-method-members-stress-expected.log
	@diff --ignore-space-change clp-revised-method-members-stress-expected.log clp-revised-method-members-stress-result.log
	@LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 $(NATIVE_ENV) sh ./native-run.sh --clp -m 3000 clp-revised-generic-method-members.led > clp-revised-generic-method-members-stress.log
	@grep -q '^finished gc$$' clp-revised-generic-method-members-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-revised-generic-method-members-stress.log > clp-revised-generic-method-members-stress-result.log
	@grep -Ev '^$$' clp-revised-generic-method-members.ref > clp-revised-generic-method-members-stress-expected.log
	@diff --ignore-space-change clp-revised-generic-method-members-stress-expected.log clp-revised-generic-method-members-stress-result.log
	@LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 $(NATIVE_ENV) sh ./native-run.sh --clp -m 1000 clp-revised-literals.led > clp-revised-literals-stress.log 2>&1
	@grep -q '^finished gc$$' clp-revised-literals-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-revised-literals-stress.log > clp-revised-literals-stress-result.log
	@grep -Ev '^$$' clp-revised-literals.ref > clp-revised-literals-stress-expected.log
	@diff --ignore-space-change clp-revised-literals-stress-expected.log clp-revised-literals-stress-result.log
	@LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 $(NATIVE_ENV) sh ./native-run.sh --clp -m 2000 clp-revised-array.led > clp-revised-array-stress.log
	@grep -q '^finished gc$$' clp-revised-array-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-revised-array-stress.log > clp-revised-array-stress-result.log
	@grep -Ev '^$$' clp-revised-array.ref > clp-revised-array-stress-expected.log
	@diff --ignore-space-change clp-revised-array-stress-expected.log clp-revised-array-stress-result.log
	@LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 $(NATIVE_ENV) sh ./native-run.sh --clp -m 2000 clp-revised-shared.led > clp-revised-shared-stress.log
	@grep -q '^finished gc$$' clp-revised-shared-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-revised-shared-stress.log > clp-revised-shared-stress-result.log
	@grep -Ev '^$$' clp-revised-shared.ref > clp-revised-shared-stress-expected.log
	@diff --ignore-space-change clp-revised-shared-stress-expected.log clp-revised-shared-stress-result.log
	@LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 $(NATIVE_ENV) sh ./native-run.sh --clp -m 3000 clp-revised-generics.led > clp-revised-generics-stress.log
	@grep -q '^finished gc$$' clp-revised-generics-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-revised-generics-stress.log > clp-revised-generics-stress-result.log
	@grep -Ev '^$$' clp-revised-generics.ref > clp-revised-generics-stress-expected.log
	@diff --ignore-space-change clp-revised-generics-stress-expected.log clp-revised-generics-stress-result.log
	@LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 $(NATIVE_ENV) sh ./native-run.sh --clp -m 3000 clp-revised-reduce.led > clp-revised-reduce-stress.log
	@grep -q '^finished gc$$' clp-revised-reduce-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-revised-reduce-stress.log > clp-revised-reduce-stress-result.log
	@grep -Ev '^$$' clp-revised-reduce.ref > clp-revised-reduce-stress-expected.log
	@diff --ignore-space-change clp-revised-reduce-stress-expected.log clp-revised-reduce-stress-result.log
	@LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 $(NATIVE_ENV) sh ./native-run.sh --clp -m 3000 clp-revised-aliases.led > clp-revised-aliases-stress.log
	@grep -q '^finished gc$$' clp-revised-aliases-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-revised-aliases-stress.log > clp-revised-aliases-stress-result.log
	@grep -Ev '^$$' clp-revised-aliases.ref > clp-revised-aliases-stress-expected.log
	@diff --ignore-space-change clp-revised-aliases-stress-expected.log clp-revised-aliases-stress-result.log
	@LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 $(NATIVE_ENV) sh ./native-run.sh --clp -m 3000 clp-revised-polymorphism.led > clp-revised-polymorphism-stress.log
	@grep -q '^finished gc$$' clp-revised-polymorphism-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-revised-polymorphism-stress.log > clp-revised-polymorphism-stress-result.log
	@grep -Ev '^$$' clp-revised-polymorphism.ref > clp-revised-polymorphism-stress-expected.log
	@diff --ignore-space-change clp-revised-polymorphism-stress-expected.log clp-revised-polymorphism-stress-result.log
	@LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 $(NATIVE_ENV) sh ./native-run.sh --clp -m 3000 clp-revised-method-functions.led > clp-revised-method-functions-stress.log
	@grep -q '^finished gc$$' clp-revised-method-functions-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-revised-method-functions-stress.log > clp-revised-method-functions-stress-result.log
	@grep -Ev '^$$' clp-revised-method-functions.ref > clp-revised-method-functions-stress-expected.log
	@diff --ignore-space-change clp-revised-method-functions-stress-expected.log clp-revised-method-functions-stress-result.log
	@LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 $(NATIVE_ENV) sh ./native-run.sh --clp -m 3000 clp-revised-method-coercion.led > clp-revised-method-coercion-stress.log
	@grep -q '^finished gc$$' clp-revised-method-coercion-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-revised-method-coercion-stress.log > clp-revised-method-coercion-stress-result.log
	@grep -Ev '^$$' clp-revised-method-coercion.ref > clp-revised-method-coercion-stress-expected.log
	@diff --ignore-space-change clp-revised-method-coercion-stress-expected.log clp-revised-method-coercion-stress-result.log
	@LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 $(NATIVE_ENV) sh ./native-run.sh -m 1000 clp-legacy-method-selection.led > clp-legacy-method-selection-stress.log
	@grep -q '^finished gc$$' clp-legacy-method-selection-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-legacy-method-selection-stress.log > clp-legacy-method-selection-stress-result.log
	@grep -Ev '^$$' clp-legacy-method-selection.ref > clp-legacy-method-selection-stress-expected.log
	@diff --ignore-space-change clp-legacy-method-selection-stress-expected.log clp-legacy-method-selection-stress-result.log
	@LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 $(NATIVE_ENV) sh ./native-run.sh --clp -m 1000 clp-legacy-method-selection.led > clp-legacy-method-selection-clp-stress.log
	@grep -q '^finished gc$$' clp-legacy-method-selection-clp-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-legacy-method-selection-clp-stress.log > clp-legacy-method-selection-clp-stress-result.log
	@grep -Ev '^$$' clp-legacy-method-selection.ref > clp-legacy-method-selection-clp-stress-expected.log
	@diff --ignore-space-change clp-legacy-method-selection-clp-stress-expected.log clp-legacy-method-selection-clp-stress-result.log
	@LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 $(NATIVE_ENV) sh ./native-run.sh --clp -m 3000 clp-revised-bounds.led > clp-revised-bounds-stress.log
	@grep -q '^finished gc$$' clp-revised-bounds-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-revised-bounds-stress.log > clp-revised-bounds-stress-result.log
	@grep -Ev '^$$' clp-revised-bounds.ref > clp-revised-bounds-stress-expected.log
	@diff --ignore-space-change clp-revised-bounds-stress-expected.log clp-revised-bounds-stress-result.log
	@LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 $(NATIVE_ENV) sh ./native-run.sh --clp -m 3000 clp-revised-specificity.led > clp-revised-specificity-stress.log
	@grep -q '^finished gc$$' clp-revised-specificity-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-revised-specificity-stress.log > clp-revised-specificity-stress-result.log
	@grep -Ev '^$$' clp-revised-specificity.ref > clp-revised-specificity-stress-expected.log
	@diff --ignore-space-change clp-revised-specificity-stress-expected.log clp-revised-specificity-stress-result.log
	@LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 $(NATIVE_ENV) sh ./native-run.sh --clp -m 3000 clp-revised-inference.led > clp-revised-inference-stress.log
	@grep -q '^finished gc$$' clp-revised-inference-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-revised-inference-stress.log > clp-revised-inference-stress-result.log
	@grep -Ev '^$$' clp-revised-inference.ref > clp-revised-inference-stress-expected.log
	@diff --ignore-space-change clp-revised-inference-stress-expected.log clp-revised-inference-stress-result.log
	@LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 $(NATIVE_ENV) sh ./native-run.sh --clp -m 3000 clp-revised-constructors.led > clp-revised-constructors-stress.log
	@grep -q '^finished gc$$' clp-revised-constructors-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-revised-constructors-stress.log > clp-revised-constructors-stress-result.log
	@grep -Ev '^$$' clp-revised-constructors.ref > clp-revised-constructors-stress-expected.log
	@diff --ignore-space-change clp-revised-constructors-stress-expected.log clp-revised-constructors-stress-result.log
	@LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 $(NATIVE_ENV) sh ./native-run.sh --clp -m 3000 clp-revised-generic-arrays.led > clp-revised-generic-arrays-stress.log
	@grep -q '^finished gc$$' clp-revised-generic-arrays-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-revised-generic-arrays-stress.log > clp-revised-generic-arrays-stress-result.log
	@grep -Ev '^$$' clp-revised-generic-arrays.ref > clp-revised-generic-arrays-stress-expected.log
	@diff --ignore-space-change clp-revised-generic-arrays-stress-expected.log clp-revised-generic-arrays-stress-result.log
	@LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 $(NATIVE_ENV) sh ./native-run.sh --clp -m 3000 clp-revised-forward.led > clp-revised-forward-stress.log
	@grep -q '^finished gc$$' clp-revised-forward-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-revised-forward-stress.log > clp-revised-forward-stress-result.log
	@grep -Ev '^$$' clp-revised-forward.ref > clp-revised-forward-stress-expected.log
	@diff --ignore-space-change clp-revised-forward-stress-expected.log clp-revised-forward-stress-result.log
	@LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 $(NATIVE_ENV) sh ./native-run.sh --clp -m 5000 clp-revised-family.led > clp-revised-family-stress.log
	@grep -q '^finished gc$$' clp-revised-family-stress.log
	@grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' clp-revised-family-stress.log > clp-revised-family-stress-result.log
	@grep -Ev '^$$' clp-revised-family.ref > clp-revised-family-stress-expected.log
	@diff --ignore-space-change clp-revised-family-stress-expected.log clp-revised-family-stress-result.log
	@echo "Native C regression and GC stress: PASS"

TOCLEAN += native-semantics.log native-gc.log numeric.log native-unbox.log native-locals.log native-calls.log native-calls-gc.log native-arrays.log native-arrays-gc.log

TOCLEAN += native-fields.log native-fields-gc.log

TOCLEAN += clp-tree.log clp-tree-gc-result.log clp-tree-stress.log clp-tree-stress-expected.log clp-tree-stress-result.log
TOCLEAN += clp-linear.log clp-linear-gc-result.log clp-linear-stress.log clp-linear-stress-expected.log clp-linear-stress-result.log
TOCLEAN += clp-linear-opt.log clp-fd-global.log clp-fd-global-gc.log clp-fd-global-stress.log clp-fd-global-stress-result.log clp-fd-global-stress-expected.log clp-fd.log clp-fd-gc-result.log clp-fd-stress.log clp-fd-stress-result.log clp-fd-stress-expected.log clp-syntax.log
TOCLEAN += clp-search.log clp-domains.log clp-gc.log native-interproc.log native-interproc-deep.log native-interproc-gc.log

# Benchmarking is opt-in; Python is not needed for the compiler or regression.
PYTHON ?= python3
BENCH_ARGS ?=
.PHONY: benchmark-native
benchmark-native:
	$(PYTHON) native-benchmark.py --build-dir "$(OBJDIR)" --cc "$(CC)" --cflags="$(CFLAGS)" --ldflags="$(LDFLAGS) $(GC_LDLIBS) $(DB_LDLIBS) $(NET_LDLIBS)" --runner="$(RUNNER)" --exe="$(EXE)" --interpreter-gc $(BENCH_ARGS)

TOCLEAN += clp-revised-enum-loops.log clp-revised-enum-loops-stress.log clp-revised-enum-loops-stress-expected.log clp-revised-enum-loops-stress-result.log
TOCLEAN += clp-revised-enum-local.log clp-revised-enum-local-stress.log clp-revised-enum-local-stress-expected.log clp-revised-enum-local-stress-result.log
TOCLEAN += clp-revised-class-local.log clp-revised-class-local-stress.log clp-revised-class-local-stress-expected.log clp-revised-class-local-stress-result.log
TOCLEAN += clp-revised-type-order.log clp-revised-type-order-stress.log clp-revised-type-order-stress-expected.log clp-revised-type-order-stress-result.log
TOCLEAN += clp-revised-method-members.log clp-revised-method-members-stress.log clp-revised-method-members-stress-expected.log clp-revised-method-members-stress-result.log
TOCLEAN += clp-revised-generic-method-members.log clp-revised-generic-method-members-stress.log clp-revised-generic-method-members-stress-expected.log clp-revised-generic-method-members-stress-result.log
TOCLEAN += clp-revised-class.log clp-revised-enum.log
TOCLEAN += clp-revised-enum-stress.log clp-revised-enum-stress-expected.log clp-revised-enum-stress-result.log

TOCLEAN += clp-revised-array.log clp-revised-queens.log clp-revised-array-stress.log clp-revised-array-stress-expected.log clp-revised-array-stress-result.log

TOCLEAN += clp-revised-shared.log clp-revised-shared-stress.log clp-revised-shared-stress-expected.log clp-revised-shared-stress-result.log

TOCLEAN += clp-revised-generics.log clp-revised-generics-stress.log clp-revised-generics-stress-expected.log clp-revised-generics-stress-result.log
TOCLEAN += clp-revised-reduce.log clp-revised-reduce-stress.log clp-revised-reduce-stress-expected.log clp-revised-reduce-stress-result.log
TOCLEAN += clp-revised-aliases.log clp-revised-aliases-stress.log clp-revised-aliases-stress-expected.log clp-revised-aliases-stress-result.log
TOCLEAN += clp-revised-polymorphism.log clp-revised-polymorphism-stress.log clp-revised-polymorphism-stress-expected.log clp-revised-polymorphism-stress-result.log
TOCLEAN += clp-revised-method-functions.log clp-revised-method-functions-stress.log clp-revised-method-functions-stress-expected.log clp-revised-method-functions-stress-result.log
TOCLEAN += clp-revised-method-coercion.log clp-revised-method-coercion-stress.log clp-revised-method-coercion-stress-expected.log clp-revised-method-coercion-stress-result.log
TOCLEAN += clp-legacy-method-selection.log clp-legacy-method-selection-clp.log clp-legacy-method-selection-stress.log clp-legacy-method-selection-stress-expected.log clp-legacy-method-selection-stress-result.log clp-legacy-method-selection-clp-stress.log clp-legacy-method-selection-clp-stress-expected.log clp-legacy-method-selection-clp-stress-result.log
TOCLEAN += clp-revised-bounds.log clp-revised-bounds-stress.log clp-revised-bounds-stress-expected.log clp-revised-bounds-stress-result.log
TOCLEAN += clp-revised-specificity.log clp-revised-specificity-stress.log clp-revised-specificity-stress-expected.log clp-revised-specificity-stress-result.log
TOCLEAN += clp-revised-inference.log clp-revised-inference-stress.log clp-revised-inference-stress-expected.log clp-revised-inference-stress-result.log
TOCLEAN += clp-revised-constructors.log clp-revised-constructors-stress.log clp-revised-constructors-stress-expected.log clp-revised-constructors-stress-result.log
TOCLEAN += clp-revised-generic-arrays.log clp-revised-generic-arrays-stress.log clp-revised-generic-arrays-stress-expected.log clp-revised-generic-arrays-stress-result.log
TOCLEAN += clp-revised-forward.log clp-revised-forward-stress.log clp-revised-forward-stress-expected.log clp-revised-forward-stress-result.log
TOCLEAN += clp-revised-family.log clp-revised-family-stress.log clp-revised-family-stress-expected.log clp-revised-family-stress-result.log

TOCLEAN += clp-fd-expr.log clp-fd-advanced.log clp-fd-advanced-gc.log clp-fd-advanced-stress.log clp-fd-advanced-stress-result.log clp-fd-advanced-stress-expected.log

TOCLEAN += clp-fd-graph.log clp-fd-graph-gc.log clp-fd-graph-stress.log clp-fd-graph-stress-result.log clp-fd-graph-stress-expected.log

TOCLEAN += clp-fd-propagation.log clp-fd-propagation-gc.log clp-fd-propagation-stress.log clp-fd-propagation-stress-result.log clp-fd-propagation-stress-expected.log
TOCLEAN += clp-fd-flexible.log clp-fd-flexible-gc.log clp-fd-flexible-stress.log clp-fd-flexible-stress-result.log clp-fd-flexible-stress-expected.log
TOCLEAN += clp-fd-resource.log clp-fd-resource-gc.log clp-fd-resource-stress.log clp-fd-resource-stress-result.log clp-fd-resource-stress-expected.log
TOCLEAN += clp-fd-incremental.log clp-fd-incremental-gc.log clp-fd-incremental-stress.log clp-fd-incremental-stress-result.log clp-fd-incremental-stress-expected.log
TOCLEAN += clp-fd-sequence.log clp-fd-sequence-gc.log clp-fd-sequence-stress.log clp-fd-sequence-stress-result.log clp-fd-sequence-stress-expected.log

TOCLEAN += clp-fd-large-schedule.log clp-fd-jobshop.log clp-fd-vrptw.log

TOCLEAN += clp-fd-ttef.log clp-fd-ttef-gc.log clp-fd-ttef-stress.log clp-fd-ttef-stress-result.log clp-fd-ttef-stress-expected.log

TOCLEAN += clp-fd-seqvars.log clp-fd-seqvars-gc.log clp-fd-vrptw-opt.log clp-fd-seqvars-stress.log clp-fd-seqvars-stress-result.log clp-fd-seqvars-stress-expected.log

TOCLEAN += clp-fd-sequence-search.log clp-fd-sequence-search-stress.log clp-fd-sequence-search-stress-result.log clp-fd-sequence-search-stress-expected.log

TOCLEAN += clp-fd-partial-energy.log clp-fd-partial-energy-stress.log clp-fd-partial-energy-stress-result.log clp-fd-partial-energy-stress-expected.log

TOCLEAN += clp-fd-seqprojection.log clp-fd-seqprojection-stress.log clp-fd-seqprojection-stress-result.log clp-fd-seqprojection-stress-expected.log
TOCLEAN += clp-fd-seqchain.log clp-fd-seqchain-stress.log clp-fd-seqchain-stress-result.log clp-fd-seqchain-stress-expected.log

TOCLEAN += clp-fd-large-energy.log clp-fd-large-energy-stress.log clp-fd-large-energy-stress-result.log clp-fd-large-energy-stress-expected.log

.PHONY: picat-regression picat-native-regression
picat-regression: $(OBJDIR)/lc$(EXE)
	$(PYTHON) Picat/run.py -- $(LC)

picat-native-regression: $(OBJDIR)/lc$(EXE)
	$(NATIVE_ENV) $(PYTHON) Picat/run.py -- sh ./native-run.sh

# Standard collection tests also run under the native regression wrapper.
.PHONY: std-collections std-collections-gc
std-collections:
	$(LC) -s 4000 -m 10000 std-collections.led > std-collections-legacy.log
	diff --ignore-space-change std-collections.ref std-collections-legacy.log
	$(LC) --clp -s 4000 -m 10000 std-collections.led > std-collections.log
	diff --ignore-space-change std-collections.ref std-collections.log
	$(LC) --clp -s 4000 -m 10000 std-collections-characters.led > std-collections-characters.log
	diff --ignore-space-change std-collections-characters.ref std-collections-characters.log

std-collections-gc:
	LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 $(LC) --clp -s 4000 -m 10000 std-collections.led > std-collections-gc.log
	grep -q '^finished gc$$' std-collections-gc.log
	grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' std-collections-gc.log > std-collections-gc-result.log
	grep -Ev '^$$' std-collections.ref > std-collections-gc-expected.log
	diff --ignore-space-change std-collections-gc-expected.log std-collections-gc-result.log

TOCLEAN += std-collections.log std-collections-legacy.log std-collections-characters.log std-collections-gc.log std-collections-gc-result.log std-collections-gc-expected.log

# Optional SQL regression. PostgreSQL uses a caller-provided, EMPTY test DB.
.PHONY: db-regression db-postgres db-regression-native db-postgres-native
ifeq ($(DB),1)
db-regression:
	printf 'sqlite\n:memory:\n' | $(LC) --clp -s 4000 -m 10000 db-orm.led > db-orm.log
	diff --ignore-space-change db-orm.ref db-orm.log
db-postgres:
	@test -n "$$LEDA_PG_DSN" || { echo "Set LEDA_PG_DSN to an empty disposable database"; exit 1; }
	printf 'postgresql\n%s\n' "$$LEDA_PG_DSN" | $(LC) --clp -s 4000 -m 10000 db-orm.led > db-postgres.log
	diff --ignore-space-change db-orm.ref db-postgres.log
else
db-regression:
	$(LC) --clp db-disabled.led > db-disabled.log
	diff --ignore-space-change db-disabled.ref db-disabled.log
db-postgres:
	@echo "PostgreSQL requires DB=1"; exit 1
endif
db-regression-native:
	$(NATIVE_ENV) $(MAKE) db-regression LC="sh ./native-run.sh"
db-postgres-native:
	$(NATIVE_ENV) $(MAKE) db-postgres LC="sh ./native-run.sh"
TOCLEAN += db-orm.log db-postgres.log db-disabled.log

# Text JSON and loopback TCP/HTTP, with independent Python peers.
.PHONY: net-regression net-regression-native
net-regression:
	$(LC) --clp -s 4000 -m 10000 json-http.led > json-http.log
	diff --ignore-space-change json-http.ref json-http.log
	LEDA_GC_TRACE=1 LEDA_GC_STRESS=1 $(LC) --clp -s 4000 -m 10000 json-http.led > json-http-gc.log
	grep -q '^finished gc$$' json-http-gc.log
	grep -Ev '^(doing gc|finished gc|space one .*|gc reserved bytes .*|$$)' json-http-gc.log > json-http-gc-result.log
	grep -Ev '^$$' json-http.ref > json-http-gc-expected.log
	diff --ignore-space-change json-http-gc-expected.log json-http-gc-result.log
	$(PYTHON) http-regression.py $(LC)
net-regression-native:
	$(NATIVE_ENV) $(MAKE) net-regression LC="sh ./native-run.sh"
TOCLEAN += json-http.log json-http-gc.log json-http-gc-result.log json-http-gc-expected.log
