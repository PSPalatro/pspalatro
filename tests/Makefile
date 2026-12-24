TARGET = font_test
OBJS = font_test.o

PSPSDK = /Users/Scott/pspdev/psp/sdk
CFLAGS = -I$(PSPSDK)/include -G0 -O2 -Wall -D_PSP_FW_VERSION=600
LIBS = -lpspgum -lpspgu -lm -lpspaudio -lpspdisplay -lpspctrl -lpspge -lpspsdk

EXTRA_TARGETS = EBOOT.PBP
PSP_EBOOT_TITLE = Font Test

include $(PSPSDK)/lib/build.mak
