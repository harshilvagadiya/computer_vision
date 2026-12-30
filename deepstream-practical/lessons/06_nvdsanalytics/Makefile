CUDA_VER ?= 13.2
NVDS_VERSION := 9.2
APP := lesson06_analytics
SRC := lesson06_analytics.cpp
OBJ := $(SRC:.cpp=.o)

DS_ROOT := /opt/nvidia/deepstream/deepstream-$(NVDS_VERSION)
LIB_INSTALL_DIR := $(DS_ROOT)/lib
PKGS := gstreamer-1.0

CFLAGS := -std=c++17 -Wall -Wextra -O2 \
          -I$(DS_ROOT)/sources/includes \
          -I/workspace/DeepStream/includes \
          -I/usr/local/cuda-$(CUDA_VER)/include \
          $(shell pkg-config --cflags $(PKGS))

LIBS := $(shell pkg-config --libs $(PKGS)) \
        -L/usr/local/cuda-$(CUDA_VER)/lib64 -lcudart \
        -L$(LIB_INSTALL_DIR) -lnvdsgst_meta -lnvds_meta -lnvdsgst_helper -lm \
        -lcuda -Wl,-rpath,$(LIB_INSTALL_DIR)

all: $(APP)
%.o: %.cpp Makefile
	$(CXX) -c -o $@ $(CFLAGS) $<
$(APP): $(OBJ) Makefile
	$(CXX) -o $@ $(OBJ) $(LIBS)
clean:
	rm -f $(OBJ) $(APP)
