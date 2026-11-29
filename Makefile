# Native MC6809 WordStar for OS-9 Level II.
.DEFAULT_GOAL := all
# Prefer a source-local toolchain, then PATH, then the compiler already built
# by the surrounding development checkout. An exported copy needs no parent:
# when none is available, build the pinned compiler in .toolchain/.
CMOC ?= $(firstword $(wildcard .toolchain/bin/cmoc) $(shell command -v cmoc 2>/dev/null) $(wildcard ../build/toolchain/cmoc-install/bin/cmoc) .toolchain/bin/cmoc)
CMOC_DEP = $(if $(findstring /,$(CMOC)),$(CMOC))
LWASM ?= lwasm
LWLINK ?= lwlink
PYTHON ?= python3
OS9 ?= os9
DISK_IMAGE ?= ws.dsk
CMOC_LIB ?= $(shell "$(CMOC)" --help | sed -n 's/^Compiler floating-point library directory: //p')
CFLAGS = --os9 -O2 --function-stack=0 -Iinclude -Isrc
HEADERS = $(wildcard src/*.h include/*.h)
MODULES = WSUI WSEDIT WSFILES WSFMT WSPRINT WSRECT WSDISK WSDBLOCK WSDSEARCH WSSTART WSBROWSE WSWINDOW WSMERGE WSSPELL WSDICT WSMFORM WSCHECK WSPUBLISH WSCORRECT WSSAVE WSREPL
RUNTIME = cmds/ws $(addprefix cmds/,$(MODULES)) cmds/WSMSGS.OVR cmds/SPELSTAR.DCT
RESIDENT = build/ws_lines.o build/ws_activity.o build/ws_input.o build/ws_view.o build/ws_navigation.o build/ws_keyboard.o build/ws_dispatch.o build/ws_row.o build/ws_cursor.o build/ws_character.o build/ws_text.o build/ws_screen.o build/ws_message.o build/ws_status.o build/ws_ruler.o

.PHONY: all cmds disk clean toolchain
all: cmds disk
cmds: $(RUNTIME)
disk: $(DISK_IMAGE)

toolchain: .toolchain/bin/cmoc

.toolchain/bin/cmoc: tools/bootstrap-cmoc.py
	$(PYTHON) tools/bootstrap-cmoc.py

.PHONY: directories
directories:
	mkdir -p build cmds

build/%.s: src/%.c $(HEADERS) Makefile $(CMOC_DEP) | directories
	"$(CMOC)" $(CFLAGS) -S --intdir=build $<

build/ws_navigation.s: CFLAGS += -DWS_RESIDENT
build/ws_dictionary_iter.s: src/ws_dictionary.c

build/%.o: build/%.s
	$(LWASM) --6809 --format=obj -o $@ $<

build/%.o: src/%.asm | directories
	$(LWASM) --6809 --format=obj -o $@ $<

build/ws: src/ws_app.c $(HEADERS) $(RESIDENT) Makefile tools/check-program.py $(CMOC_DEP) | directories
	cd build && "$(if $(findstring /,$(CMOC)),$(abspath $(CMOC)),$(CMOC))" --os9 -O2 --add-os9-stack-space=3072 --function-stack=0 --intdir=. -I../src -I../include --intermediate -o ws ../src/ws_app.c $(notdir $(RESIDENT))
	$(PYTHON) tools/check-program.py $@

cmds/ws: build/ws | directories
	cp $< $@

build/WSUI.raw: build/ws_extra_entry.o build/ws_extra_ui.o src/ws_extra.link Makefile
	$(LWLINK) --format=raw --script=src/ws_extra.link --map=build/WSUI.map -o $@ $(filter %.o,$^) -L"$(CMOC_LIB)" -lcmoc-std-os9 -lcmoc-crt-os9

build/WSEDIT.raw: build/ws_extra_entry.o build/ws_extra_edit.o src/ws_extra.link Makefile
	$(LWLINK) --format=raw --script=src/ws_extra.link --map=build/WSEDIT.map -o $@ $(filter %.o,$^) -L"$(CMOC_LIB)" -lcmoc-std-os9 -lcmoc-crt-os9

build/WSFILES.raw: build/ws_extra_entry.o build/ws_extra_files.o build/ws_rect.o build/ws_file.o src/ws_extra.link Makefile
	$(LWLINK) --format=raw --script=src/ws_extra.link --map=build/WSFILES.map -o $@ $(filter %.o,$^) -L"$(CMOC_LIB)" -lcmoc-std-os9 -lcmoc-crt-os9

build/WSFMT.raw: build/ws_extra_entry.o build/ws_extra_format.o build/ws_format.o src/ws_extra.link Makefile
	$(LWLINK) --format=raw --script=src/ws_extra.link --map=build/WSFMT.map -o $@ $(filter %.o,$^) -L"$(CMOC_LIB)" -lcmoc-std-os9 -lcmoc-crt-os9

build/WSPRINT.raw: build/ws_extra_entry.o build/ws_extra_print.o src/ws_extra.link Makefile
	$(LWLINK) --format=raw --script=src/ws_extra.link --map=build/WSPRINT.map -o $@ $(filter %.o,$^) -L"$(CMOC_LIB)" -lcmoc-std-os9 -lcmoc-crt-os9

build/WSRECT.raw: build/ws_extra_entry.o build/ws_extra_rect.o build/ws_rect.o src/ws_extra.link Makefile
	$(LWLINK) --format=raw --script=src/ws_extra.link --map=build/WSRECT.map -o $@ $(filter %.o,$^) -L"$(CMOC_LIB)" -lcmoc-std-os9 -lcmoc-crt-os9

build/WSDISK.raw: build/ws_extra_entry.o build/ws_extra_disk.o build/ws_store.o build/ws_paging.o build/ws_patch.o src/ws_extra.link Makefile
	$(LWLINK) --format=raw --script=src/ws_extra.link --map=build/WSDISK.map -o $@ $(filter %.o,$^) -L"$(CMOC_LIB)" -lcmoc-std-os9 -lcmoc-crt-os9

build/WSDBLOCK.raw: build/ws_extra_entry.o build/ws_extra_dblock.o build/ws_store.o build/ws_store_block.o build/ws_patch.o src/ws_extra.link Makefile
	$(LWLINK) --format=raw --script=src/ws_extra.link --map=build/WSDBLOCK.map -o $@ $(filter %.o,$^) -L"$(CMOC_LIB)" -lcmoc-std-os9 -lcmoc-crt-os9

build/WSDSEARCH.raw: build/ws_extra_entry.o build/ws_extra_dsearch.o build/ws_store.o build/ws_patch.o src/ws_extra.link Makefile
	$(LWLINK) --format=raw --script=src/ws_extra.link --map=build/WSDSEARCH.map -o $@ $(filter %.o,$^) -L"$(CMOC_LIB)" -lcmoc-std-os9 -lcmoc-crt-os9

build/WSSTART.raw: build/ws_extra_entry.o build/ws_extra_start.o build/ws_cli.o src/ws_extra.link Makefile
	$(LWLINK) --format=raw --script=src/ws_extra.link --map=build/WSSTART.map -o $@ $(filter %.o,$^) -L"$(CMOC_LIB)" -lcmoc-std-os9 -lcmoc-crt-os9

build/WSBROWSE.raw: build/ws_extra_entry.o build/ws_extra_browse.o src/ws_extra.link Makefile
	$(LWLINK) --format=raw --script=src/ws_extra.link --map=build/WSBROWSE.map -o $@ $(filter %.o,$^) -L"$(CMOC_LIB)" -lcmoc-std-os9 -lcmoc-crt-os9

build/WSWINDOW.raw: build/ws_extra_entry.o build/ws_extra_window.o build/ws_patch.o src/ws_extra.link Makefile
	$(LWLINK) --format=raw --script=src/ws_extra.link --map=build/WSWINDOW.map -o $@ $(filter %.o,$^) -L"$(CMOC_LIB)" -lcmoc-std-os9 -lcmoc-crt-os9

build/WSMERGE.raw: build/ws_extra_entry.o build/ws_extra_merge.o src/ws_extra.link Makefile
	$(LWLINK) --format=raw --script=src/ws_extra.link --map=build/WSMERGE.map -o $@ $(filter %.o,$^) -L"$(CMOC_LIB)" -lcmoc-std-os9 -lcmoc-crt-os9

build/WSSPELL.raw: build/ws_extra_entry.o build/ws_extra_spell.o src/ws_extra.link Makefile
	$(LWLINK) --format=raw --script=src/ws_extra.link --map=build/WSSPELL.map -o $@ $(filter %.o,$^) -L"$(CMOC_LIB)" -lcmoc-std-os9 -lcmoc-crt-os9

build/WSDICT.raw: build/ws_extra_entry.o build/ws_extra_dict.o build/ws_dictionary_iter.o src/ws_extra.link Makefile
	$(LWLINK) --format=raw --script=src/ws_extra.link --map=build/WSDICT.map -o $@ $(filter %.o,$^) -L"$(CMOC_LIB)" -lcmoc-std-os9 -lcmoc-crt-os9

build/WSMFORM.raw: build/ws_extra_entry.o build/ws_extra_mform.o src/ws_extra.link Makefile
	$(LWLINK) --format=raw --script=src/ws_extra.link --map=build/WSMFORM.map -o $@ $(filter %.o,$^) -L"$(CMOC_LIB)" -lcmoc-std-os9 -lcmoc-crt-os9

build/WSCHECK.raw: build/ws_extra_entry.o build/ws_extra_scheck.o build/ws_dictionary.o src/ws_extra.link Makefile
	$(LWLINK) --format=raw --script=src/ws_extra.link --map=build/WSCHECK.map -o $@ $(filter %.o,$^) -L"$(CMOC_LIB)" -lcmoc-std-os9 -lcmoc-crt-os9

build/WSPUBLISH.raw: build/ws_extra_entry.o build/ws_extra_publish.o src/ws_extra.link Makefile
	$(LWLINK) --format=raw --script=src/ws_extra.link --map=build/WSPUBLISH.map -o $@ $(filter %.o,$^) -L"$(CMOC_LIB)" -lcmoc-std-os9 -lcmoc-crt-os9

build/WSCORRECT.raw: build/ws_extra_entry.o build/ws_extra_correct.o src/ws_extra.link Makefile
	$(LWLINK) --format=raw --script=src/ws_extra.link --map=build/WSCORRECT.map -o $@ $(filter %.o,$^) -L"$(CMOC_LIB)" -lcmoc-std-os9 -lcmoc-crt-os9

build/WSSAVE.raw: build/ws_extra_entry.o build/ws_extra_save.o build/ws_store.o build/ws_patch.o src/ws_extra.link Makefile
	$(LWLINK) --format=raw --script=src/ws_extra.link --map=build/WSSAVE.map -o $@ $(filter %.o,$^) -L"$(CMOC_LIB)" -lcmoc-std-os9 -lcmoc-crt-os9

build/WSREPL.raw: build/ws_extra_entry.o build/ws_extra_replace.o build/ws_store.o build/ws_patch.o src/ws_extra.link Makefile
	$(LWLINK) --format=raw --script=src/ws_extra.link --map=build/WSREPL.map -o $@ $(filter %.o,$^) -L"$(CMOC_LIB)" -lcmoc-std-os9 -lcmoc-crt-os9

cmds/%: build/%.raw tools/package-module.py | directories
	$(PYTHON) tools/package-module.py $< $@ build/$*.map

cmds/WSMSGS.OVR: resources/WSMSGS.OVR | directories
	cp $< $@

cmds/SPELSTAR.DCT: resources/SPELSTAR.DCT | directories
	cp $< $@

$(DISK_IMAGE): $(RUNTIME) docs/ALICE.TXT tools/make-disk.py Makefile
	$(PYTHON) tools/make-disk.py --os9 "$(OS9)" "$@"

clean:
	rm -rf build cmds
	rm -f ws.dsk

# Keep C-generated assembly and objects for incremental builds.
.SECONDARY:
