.PHONY: all release debug

all: release

clean:
	rm -r build-release build-debug

release: build-release
	meson compile -C build-release

debug: build-debug
	meson compile -C build-debug


build-release:
	meson setup build-release

build-debug:
	meson setup build-debug
