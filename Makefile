# Builds PMShell with GCC for Windows (MinGW-w64, for example w64devkit).
# Run "make" in this folder. The result is build/pmshell.exe, and beside
# it build/winfile.exe, the File Manager, which has a Makefile of its own.
#
# PMShell is linked without the C runtime library, so the one file
# is all there is: nothing to install beside it.

CC      = gcc
WINDRES = windres

SRC   = src
OUT   = build
EXE   = $(OUT)/pmshell.exe

# The folders of src/ are for people: no two files have the same name, and
# each includes the others by name alone.
SOURCES = $(wildcard $(SRC)/*.c $(SRC)/*/*.c)
FOLDERS = $(patsubst %/,%,$(sort $(dir $(SOURCES))))
OBJECTS = $(patsubst %.c,$(OUT)/%.o,$(notdir $(SOURCES))) $(OUT)/pmshell.res.o
HEADERS = $(wildcard $(SRC)/*.h $(SRC)/*/*.h)
INCLUDE = $(addprefix -I,$(FOLDERS))
vpath %.c $(FOLDERS) tests

CFLAGS  = -Os -Wall -Wextra -Werror -DUNICODE -D_UNICODE -ffreestanding $(INCLUDE)
LDFLAGS = -nostdlib -mwindows -s -Wl,--entry,$(ENTRY)
LIBS    = -lkernel32 -luser32 -lgdi32 -ladvapi32 -lshell32 -lshlwapi -lcomctl32 \
          -lcomdlg32 -lole32 -loleaut32 -loleacc -luuid -lgcc

# A 32-bit build names the entry point the way the stdcall convention does.
ifneq (,$(findstring i686,$(shell $(CC) -dumpmachine)))
ENTRY = _PMShellEntry@0
else
ENTRY = PMShellEntry
endif

all: $(EXE) filemanager $(OUT)/pmshell.chm $(OUT)/winfile.chm

filemanager:
	$(MAKE) -C winfile OUT=$(abspath $(OUT))

$(EXE): $(OBJECTS)
	$(CC) $(LDFLAGS) -o $@ $(OBJECTS) $(LIBS)

$(OUT)/%.o: %.c $(HEADERS) | $(OUT)
	$(CC) $(CFLAGS) -c -o $@ $<

$(OUT)/pmshell.res.o: $(SRC)/pmshell.rc $(SRC)/lang/en-US.rc $(wildcard $(SRC)/icons/*.ico) $(HEADERS) | $(OUT)
	$(WINDRES) -I $(SRC) -o $@ $<

$(OUT):
	mkdir -p $(OUT)

# The help file is kept built, so that nobody needs a help compiler to
# build PMShell. After a change to help/ or winfile/help/ run "make help", with chmcmd of
# Free Pascal on the PATH.
$(OUT)/pmshell.chm: help/pmshell.chm | $(OUT)
	cp $< $@

$(OUT)/winfile.chm: winfile/help/winfile.chm | $(OUT)
	cp $< $@

help:
	cd help && chmcmd pmshell.hhp
	cp help/help.css winfile/help/help.css
	cd winfile/help && chmcmd winfile.hhp

# The tests: PMShell's own modules, without its entry point, and the
# files in tests/, as one console program. It is linked with the C
# runtime, which the tests may use though PMShell does not.
#
#   make test                    builds the tests and runs them
#   make test TEST_WORK=folder   lets them work in a folder of your choosing
#
# The tests write only inside a folder of their own, which they make in
# TEST_WORK and remove when they are done.

TEST_WORK    = $(OUT)
TEST_EXE     = $(OUT)/pmshell_tests.exe
TEST_SOURCES = $(filter-out $(SRC)/main.c $(SRC)/nocrt.c,$(SOURCES)) $(wildcard tests/*.c)
TEST_HEADERS = $(HEADERS) $(wildcard tests/*.h)
TEST_CFLAGS  = -Os -Wall -Wextra -Werror -DUNICODE -D_UNICODE $(INCLUDE)
TEST_LIBS    = -lshell32 -lshlwapi -lcomctl32 -lcomdlg32 -lole32 -loleaut32 -loleacc -luuid -lgdi32

test: $(TEST_EXE)
	$(TEST_EXE) --work $(TEST_WORK)
	$(MAKE) -C winfile test OUT=$(abspath $(OUT)) TEST_WORK=$(abspath $(TEST_WORK))

# Compiled apart from the program's own objects, which know no C runtime. One
# file at a time, so that "make -j8 test" can use all of the processor.
TEST_OBJECTS = $(patsubst %.c,$(OUT)/tests/%.o,$(notdir $(TEST_SOURCES)))

$(TEST_EXE): $(TEST_OBJECTS) $(OUT)/pmshell.res.o
	$(CC) -mconsole -o $@ $(TEST_OBJECTS) $(OUT)/pmshell.res.o $(TEST_LIBS)

$(OUT)/tests/%.o: %.c $(TEST_HEADERS) | $(OUT)/tests
	$(CC) $(TEST_CFLAGS) -c -o $@ $<

$(OUT)/tests:
	mkdir -p $@

clean:
	rm -rf $(OUT)

.PHONY: all filemanager help test clean
