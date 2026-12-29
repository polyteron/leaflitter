CC=gcc
CXX=g++

CFLAGS=-g -O0 -fPIC -fmax-errors=10
CXXFLAGS=-g -O0 -fPIC -fmax-errors=10
#  -fcallgraph-info

GCC_VERSION    := $(shell $(CXX) -dumpfullversion)
GCC_PLUGIN_DIR := $(shell $(CXX) -print-file-name=plugin)

ifeq ($(wildcard $(GCC_PLUGIN_DIR)/include/gcc-plugin.h),)
$(error GCC plugin headers not found for $(CXX); install gcc-<ver>-plugin-dev)
endif
###
INC_GCC_PLUGIN=-I$(GCC_PLUGIN_DIR)/include

INCLUDES=$(INC_GCC_PLUGIN) -I.

LIB_DL=-ldl

PLUGIN_VERSION=0.50

#####################
OBJS=dump_plugin.o \
     dumper.o 
#     linkedlist.o

leaflitter.so: $(OBJS)
	$(CXX) -fPIC -shared -fno-rtti $(INCLUDES) $(LIB_DL) $^ -o $@

dump_plugin.o: dump_plugin.c
	$(CXX) $(CXXFLAGS) $(INCLUDES) -fpermissive -DPLUGIN_VERSION=$(PLUGIN_VERSION) -c $< -o $@

dumper.o: dumper.c
	$(CXX) $(CXXFLAGS) $(INCLUDES) -fpermissive -c $< -o $@

#linkedlist.o: linkedlist.c
#	$(CXX) $(CFLAGS) $(INCLUDES) $(INC_GLIB) -c $< -o $@

clean:
	rm -f *.o *.ci leaflitter.so
