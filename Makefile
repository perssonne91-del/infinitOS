BUILD_DIR ?= build

.PHONY: all iso clean

all: iso

iso:
	BUILD_DIR="$(BUILD_DIR)" ./linux/build.sh

clean:
	rm -rf $(BUILD_DIR)
