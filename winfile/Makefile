# Builds File Manager with GCC for Windows (MinGW-w64, for example
# w64devkit). "make" and "make test" in the folder above run this too.
#
# Unlike PMShell itself, File Manager is linked with the C runtime and
# has one C++ file; it came that way. Both are linked in, so that it is
# still one file with nothing to install beside it.

CC      = gcc
CXX     = g++
WINDRES = windres

SRC = src
OUT = ../build
OBJ = $(OUT)/winfile
EXE = $(OUT)/winfile.exe

SOURCES = $(wildcard $(SRC)/*.c)
OBJECTS = $(patsubst $(SRC)/%.c,$(OBJ)/%.o,$(SOURCES)) $(OBJ)/viewer.o $(OBJ)/textdlg.o $(OBJ)/editkeys.o $(OBJ)/frontpass.o $(OBJ)/http.o $(OBJ)/standin.o $(OBJ)/parcel.o $(OBJ)/percentbar.o $(OBJ)/safename.o $(OBJ)/win2000.o $(OBJ)/names2000.o $(OBJ)/wfgoto.o $(OBJ)/res.o
HEADERS = $(wildcard $(SRC)/*.h) $(SHARED)/dialogs/viewer.h $(SHARED)/dialogs/textdlg.h $(SHARED)/dialogs/editkeys.h $(SHARED)/apps/frontpass.h \
          $(SHARED)/apps/standin.h $(SHARED)/update/http.h $(SHARED)/parcel.h $(SHARED)/percentbar.h $(SHARED)/safename.h $(SHARED)/spin.h $(SHARED)/version.h

# What is ours and not Microsoft's, and what is shared with PMShell.
OUR_FILES = wfa11y wfaddress wfapps wfback wfbook wfcolumns wfdeskmenu wfenlarge wfgotoset wfheads wfinks wflabels wflink wfmark wfmenu wfneticon wfnetclip wfnetdav wfnetdavput wfnetdrive wfnetfetch wfnetfile wfnetfind wfnetftp wfnetftplist wfnetindex wfnetjobs wfnetline wfnetlocal wfnetmenu wfnetplace wfnetprogress wfnetqueue wfnetsave wfnetsend wfnetshare wfnetspeed wfnettree wfnettrust wfnetvault wfnetview wfnetweb wfnetwho wfnetwork wfonce wfopenwith wfpair wfpictures wfrecycle wfshow wfsort wfsplit wftoolpics wfup wfxp
SHARED    = ../src

DEFINES = -DUNICODE -D_UNICODE -DLFN -DFASTMOVE -DUSELASTDOT -DMEMDOUBLE \
          -DSTRSAFE_NO_DEPRECATE -DWINVER=0x0600 -D_WIN32_WINNT=0x0600

# Microsoft's code is taken as it is, warnings and all; ours is held to
# the same standard as the rest of PMShell.
CFLAGS   = -Os -w $(DEFINES)
CXXFLAGS = -Os -w $(DEFINES)
OURS     = -Os -Wall -Wextra -Werror -Wno-unknown-pragmas -Wno-attributes $(DEFINES)

LDFLAGS = -s -mwindows -static
LIBS    = -lgdi32 -luser32 -ladvapi32 -lcomctl32 -lole32 -lshlwapi -lshell32 \
          -loleaut32 -lversion -lsecur32 -luuid -lnetapi32 -lmpr -lws2_32 -lcrypt32

all: $(EXE)

$(EXE): $(OBJECTS)
	$(CXX) $(LDFLAGS) -o $@ $(OBJECTS) $(LIBS)

$(addprefix $(OBJ)/,$(OUR_FILES:=.o)): $(OBJ)/%.o: $(SRC)/%.c $(HEADERS) | $(OBJ)
	$(CC) $(OURS) -c -o $@ $<

$(OBJ)/viewer.o: $(SHARED)/dialogs/viewer.c $(SHARED)/dialogs/viewer.h | $(OBJ)
	$(CC) $(OURS) -c -o $@ $<

$(OBJ)/textdlg.o: $(SHARED)/dialogs/textdlg.c $(SHARED)/dialogs/textdlg.h | $(OBJ)
	$(CC) $(OURS) -c -o $@ $<

$(OBJ)/editkeys.o: $(SHARED)/dialogs/editkeys.c $(SHARED)/dialogs/editkeys.h | $(OBJ)
	$(CC) $(OURS) -c -o $@ $<

$(OBJ)/frontpass.o: $(SHARED)/apps/frontpass.c $(SHARED)/apps/frontpass.h | $(OBJ)
	$(CC) $(OURS) -c -o $@ $<

$(OBJ)/http.o: $(SHARED)/update/http.c $(SHARED)/update/http.h | $(OBJ)
	$(CC) $(OURS) -c -o $@ $<

$(OBJ)/standin.o: $(SHARED)/apps/standin.c $(SHARED)/apps/standin.h | $(OBJ)
	$(CC) $(OURS) -c -o $@ $<

$(OBJ)/parcel.o: $(SHARED)/parcel.c $(SHARED)/parcel.h $(SHARED)/spin.h | $(OBJ)
	$(CC) $(OURS) -c -o $@ $<

$(OBJ)/percentbar.o: $(SHARED)/percentbar.c $(SHARED)/percentbar.h | $(OBJ)
	$(CC) $(OURS) -c -o $@ $<

$(OBJ)/safename.o: $(SHARED)/safename.c $(SHARED)/safename.h | $(OBJ)
	$(CC) $(OURS) -c -o $@ $<

$(OBJ)/win2000.o: $(SHARED)/win2000.c | $(OBJ)
	$(CC) $(OURS) -c -o $@ $<

$(OBJ)/names2000.o: $(SHARED)/names2000.c $(SHARED)/names2000.h | $(OBJ)
	$(CC) $(OURS) -c -o $@ $<

$(OBJ)/%.o: $(SRC)/%.c $(HEADERS) | $(OBJ)
	$(CC) $(CFLAGS) -c -o $@ $<

$(OBJ)/%.o: $(SRC)/%.cpp $(HEADERS) | $(OBJ)
	$(CXX) $(CXXFLAGS) -c -o $@ $<

$(OBJ)/res.o: $(SRC)/res.rc $(wildcard $(SRC)/lang/*) $(HEADERS) | $(OBJ)
	$(WINDRES) -DNOWINRES -I $(SRC) -o $@ $<

$(OBJ):
	mkdir -p $(OBJ)

# The tests start the real File Manager on a desktop nobody sees. They
# write only in a folder of their own inside TEST_WORK.
TEST_WORK = $(OUT)
TEST_EXE  = $(OUT)/winfile_tests.exe

test: $(TEST_EXE) $(EXE)
	$(TEST_EXE) --exe $(EXE) --work $(TEST_WORK)

$(TEST_EXE): tests/test_winfile.c $(SRC)/wfenlarge.c $(HEADERS) | $(OBJ)
	$(CC) -Os -Wall -Wextra -Werror -DUNICODE -D_UNICODE -mconsole -o $@ $< $(SRC)/wfenlarge.c \
		-lgdi32 -lshell32 -lshlwapi -lole32 -loleaut32 -loleacc -luuid -lws2_32

clean:
	rm -rf $(OBJ) $(EXE) $(TEST_EXE)

.PHONY: all test clean
