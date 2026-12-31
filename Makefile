# =====================================================================
# NMAKE - CursorSet: pure Win32 C, no CRT, Windows XP compatible.
#   nmake                          -> build\x64\debug\cursorset.exe
#   nmake ARCH=x86                 -> build\x86\debug\cursorset.exe
#   nmake CONFIG=release           -> build\x64\release\cursorset.exe
#   nmake ARCH=x86 CONFIG=release  -> build\x86\release\cursorset.exe
# =====================================================================

!IF "$(ARCH)" == "x86"
ARCH_DIR = x86
SUBSYS   = /SUBSYSTEM:WINDOWS,5.01
!ELSE
ARCH_DIR = x64
SUBSYS   = /SUBSYSTEM:WINDOWS
!ENDIF

!IF "$(CONFIG)" == "release"
CONFIG_DIR = release
!IF "$(ARCH)" == "x86"
OPT_FLAGS     = /O1 /DNDEBUG /GL /GF /Gw
EXTRA_LDFLAGS = /LTCG /FIXED /OPT:ICF=2
!ELSE
OPT_FLAGS     = /O1 /DNDEBUG /GL /GF /Gw
EXTRA_LDFLAGS = /LTCG /FIXED /MERGE:.pdata=.text /OPT:ICF=2
!ENDIF
!ELSE
CONFIG_DIR = debug
OPT_FLAGS  = /Od /Zi
!ENDIF

OUTDIR = build\$(ARCH_DIR)\$(CONFIG_DIR)
EXE    = $(OUTDIR)\cursorset.exe
RES    = $(OUTDIR)\main.res

!IF "$(CONFIG)" == "release"
PDB_CFLAGS   =
PDB_LDFLAGS  =
!ELSE
PDB_CFLAGS   = /Fd$(OUTDIR)\cursorset.pdb
PDB_LDFLAGS  = /PDB:$(OUTDIR)\cursorset.pdb
!ENDIF

SRCS = main.c config.c tray.c autoclick.c autoclick_dialog.c status.c hotkey_dialog.c overlay.c particles.c particle_window.c effect_window.c layer_window.c blend.c palette.c particle_render.c cursor_zoom.c cursor_wrap.c edge_barrier.c cursor_hide.c clickfx.c spotlight.c color_picker.c keyviz.c smallfont.c textlabel.c ruler.c mark.c window_reveal.c about.c util.c lang.c
HDRS = main.h resource.h util.h config.h tray.h autoclick.h autoclick_dialog.h status.h hotkey_dialog.h overlay.h particles.h particle_window.h effect_window.h layer_window.h blend.h palette.h particle_render.h cursor_zoom.h cursor_wrap.h edge_barrier.h cursor_hide.h clickfx.h spotlight.h color_picker.h keyviz.h smallfont.h textlabel.h ruler.h mark.h window_reveal.h about.h lang.h
RCS  = main.rc
ICOS = tray1.ico

BASE_CFLAGS = /nologo /TC /W4 /wd4100 /utf-8 /DUNICODE /D_UNICODE /GS- /Gy /Zc:inline
MY_CFLAGS   = $(BASE_CFLAGS) $(OPT_FLAGS)
LIBS = user32.lib kernel32.lib gdi32.lib shell32.lib

all: $(EXE)

$(EXE): $(SRCS) $(HDRS) $(RCS) $(ICOS) Makefile
	@if not exist "$(OUTDIR)" mkdir "$(OUTDIR)"
	@rc /nologo /i . /fo $(RES) $(RCS)
	@cl.exe $(MY_CFLAGS) $(PDB_CFLAGS) /Fo$(OUTDIR)\ /Fe$(EXE) $(SRCS) /link $(PDB_LDFLAGS) $(SUBSYS) /ENTRY:EntryPoint /OPT:REF /OPT:ICF /MERGE:.rdata=.text /MERGE:.00cfg=.text $(EXTRA_LDFLAGS) $(LIBS) $(RES)
	@echo [$(ARCH_DIR)\$(CONFIG_DIR)] built $(EXE)

clean:
	@if exist build rmdir /S /Q build
	@del /Q *.obj *.pdb *.ilk *.idb *.exp *.lib 2>nul
	@echo cleaned.
