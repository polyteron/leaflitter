CC=gcc
CXX?=g++

CFLAGS=-g -O0 -fPIC -fmax-errors=10
CXXFLAGS?=-g -O0 -fmax-errors=10

# Always needed for a plugin, even if CXXFLAGS is overridden
PLUGIN_FLAGS=-fPIC -fno-rtti
#  -fcallgraph-info

GCC_VERSION    := $(shell $(CXX) -dumpfullversion)
GCC_PLUGIN_DIR := $(shell $(CXX) -print-file-name=plugin)

# The field table in dumper.c follows this version's tree codes
TABLE_VERSION=14

# Cleaning doesn't need the compiler checks
ifneq ($(MAKECMDGOALS),clean)
ifeq ($(wildcard $(GCC_PLUGIN_DIR)/include/gcc-plugin.h),)
$(error GCC plugin headers not found for $(CXX); install gcc-<ver>-plugin-dev)
endif
ifneq ($(firstword $(subst ., ,$(GCC_VERSION))),$(TABLE_VERSION))
$(warning FieldTable[] is for GCC $(TABLE_VERSION), but $(CXX) is $(GCC_VERSION))
endif
endif
###
INC_GCC_PLUGIN=-I$(GCC_PLUGIN_DIR)/include

INCLUDES=$(INC_GCC_PLUGIN) -I.

LIB_DL=-ldl

PLUGIN_VERSION=0.90

#####################
OBJS=dump_plugin.o \
     dumper.o 
#     linkedlist.o

leaflitter.so: $(OBJS)
	$(CXX) $(PLUGIN_FLAGS) -shared $^ $(LIB_DL) -o $@

dump_plugin.o: dump_plugin.c dumper.h
	$(CXX) $(CXXFLAGS) $(PLUGIN_FLAGS) $(INCLUDES) -fpermissive -DPLUGIN_VERSION=$(PLUGIN_VERSION) -c $< -o $@

dumper.o: dumper.c dumper.h
	$(CXX) $(CXXFLAGS) $(PLUGIN_FLAGS) $(INCLUDES) -fpermissive -c $< -o $@

#linkedlist.o: linkedlist.c
#	$(CXX) $(CFLAGS) $(INCLUDES) $(INC_GLIB) -c $< -o $@

.PHONY: clean
clean:
	rm -f *.o *.ci leaflitter.so
