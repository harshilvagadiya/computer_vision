# Lesson 01 Makefile — verified against DeepStream 9.2 `deepstream-test1/Makefile`
CUDA_VER ?= 13.2
NVDS_VERSION := 9.2

APP := lesson01_test1
SRC := lesson01_test1.c
OBJ := $(SRC:.c=.o)

DS_ROOT         := /opt/nvidia/deepstream/deepstream-$(NVDS_VERSION)
LIB_INSTALL_DIR := $(DS_ROOT)/lib
PKGS            := gstreamer-1.0

CFLAGS := -Wall -Wextra -O2 \
          -I$(DS_ROOT)/sources/includes \
          -I/workspace/DeepStream/includes \
          -I/usr/local/cuda-$(CUDA_VER)/include \
          $(shell pkg-config --cflags $(PKGS))

LIBS := $(shell pkg-config --libs $(PKGS)) \
        -L/usr/local/cuda-$(CUDA_VER)/lib64 -lcudart \
        -L$(LIB_INSTALL_DIR) -lnvdsgst_meta -lnvds_meta -lnvdsgst_helper \
        -lcuda -Wl,-rpath,$(LIB_INSTALL_DIR)

all: $(APP)

%.o: %.c Makefile
	$(CC) -c -o $@ $(CFLAGS) $<

$(APP): $(OBJ) Makefile
	$(CC) -o $@ $(OBJ) $(LIBS)

clean:
	rm -f $(OBJ) $(APP)
