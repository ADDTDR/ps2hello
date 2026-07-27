EE_BIN  = hello.elf
EE_OBJS = main.o
EE_LIBS = -ldraw -lgraph -ldma -ldebug -lm

# Include global rules (Using the explicit global macros)

# EE_LIBS = -ldraw -lgraph -ldma -ldebug

include $(PS2DEV)/ps2sdk/samples/Makefile.pref
include $(PS2DEV)/ps2sdk/samples/Makefile.eeglobal
