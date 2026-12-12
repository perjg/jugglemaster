include ../../Makefile.cfg

CXXFLAGS+=-Wall -fsigned-char `aalib-config --cflags` -I../../src/jmlib -DLOCALEDIR=\"$(LOCALEDIR)\"
CFLAGS+=-Wall -fsigned-char `aalib-config --cflags` -I../../src/jmlib
LIBS+=`aalib-config --libs` -L../../src/jmlib -ljm
BINARY=aajm
INSTALL=install

ifeq ($(shell uname), Darwin)
LIBS+=`aalib-config --libs` -L../../src/jmlib -ljm -lintl
endif

ifeq ($(HAVE_FFMPEG), 1)
CXXFLAGS+=-DHAVE_AVCODEC_H -I$(FFMPEG_PREFIX)/libavcodec
CFLAGS+=-DHAVE_AVCODEC_H -I$(FFMPEG_PREFIX)/libavcodec
LDFLAGS+=-L$(FFMPEG_PREFIX)/libavcodec -lz
LIBS+=-lavcodec -lz
endif

ifeq ($(DEBUG), 1)
CXXFLAGS += -g -Werror
endif

OBJ=aa_drawcircle.o aa_drawline.o aajm.o aampeg.o

all: aajm aajm-remote

aajm: jm_lib $(OBJ)
	$(CXX) $(LDFLAGS) -o $(BINARY) $(OBJ) $(LIBS)

jm_lib:
	$(MAKE) -C ../../src/jmlib

install:
	mkdir -p $(INSTALLDIR)/bin
	$(INSTALL) $(BINARY) $(INSTALLDIR)/bin
	$(INSTALL) aajm-remote $(INSTALLDIR)/bin
	mkdir -p $(LOCALEDIR)/es_AR/LC_MESSAGES
	$(INSTALL) locale/es_AR/LC_MESSAGES/aajm.mo $(LOCALEDIR)/es_AR/LC_MESSAGES/aajm.mo

clean:
	rm -f *.o core aajm aajm-remote
	$(MAKE) -C ../../src/jmlib clean
	rm -f $(LOCALEDIR)/es_AR/LC_MESSAGES/aajm.mo
