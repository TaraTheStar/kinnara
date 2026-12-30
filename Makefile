# Host-side checks. They need g++ and python3, and nothing of the OP-1 toolchain.
#   make test    the chord engine's tests, and the rules a pack's code must keep
#   make test-pack  the chord pack's own logic: knobs, setting keys, the settings' file (OPEN_FIELD as below; needs g++ -m32)
#   make syntax  the pack's source parsed against open-field's header (OPEN_FIELD = a checkout of open-field)
#   make preview the chord pack's page painted on the host, build/page-*.png (OPEN_FIELD as above; needs g++ -m32)
#   make pictures the three of them the READMEs show, into iris/img/ (after a change to the page)
# The pack itself is built by build.py (see README.md).

CXX ?= g++
OPEN_FIELD ?= ../open-field
HOST = -std=c++17 -O1 -g -Wall -Wextra -fsanitize=address,undefined
BARE = -std=c++11 -ffreestanding -fno-exceptions -fno-rtti -Wall -Wextra

.PHONY: test test-pack lint syntax preview pictures clean

test: lint build/test_core
	./build/test_core

build/test_core: iris/tests/test_core.cpp iris/iris_core.h
	@mkdir -p build
	$(CXX) $(HOST) -o $@ iris/tests/test_core.cpp

# The pack itself, with stand-ins for the base's calls, fed keys, knobs and frames. 32 bits, as the unit is.
test-pack:
	@mkdir -p build
	$(CXX) $(HOST) -m32 -I $(OPEN_FIELD)/module -o build/test_knobs iris/tests/test_knobs.cpp
	./build/test_knobs

# The portable part is compiled as the pack compiles it: freestanding, with no library to fall back on.
lint:
	$(CXX) $(BARE) -nostdinc -Werror -fsyntax-only -x c++ iris/iris_core.h
	python3 -I tools/lint.py iris/iris_core.h iris/iris.cpp

syntax:
	$(CXX) $(BARE) -m32 -fsyntax-only -I $(OPEN_FIELD)/module iris/iris.cpp

# The page as iris/iris.cpp paints it, with the unit's own letters read out of open-field's source.
preview:
	@mkdir -p build
	sed -n '/static const u8 FONT\[GLYPHS\]\[GLYPH_TALL\] = {/,/^};/p' $(OPEN_FIELD)/module/build_r6b_paint.cpp | sed '1d;$$d' > build/font.inc
	$(CXX) -std=c++17 -m32 -Wall -Wextra -I $(OPEN_FIELD)/module -I build -o build/preview iris/tests/preview.cpp
	./build/preview build
	python3 -I tools/ppm_to_png.py build/page-*.ppm

# The pictures the READMEs show: three of the preview's, each pixel doubled. And the garden alone, as open-field's
# install page wants a thumbnail: 5 by 4, on a clear ground, drawn for a light page.
pictures: preview
	@mkdir -p build/pictures iris/img
	cp build/page-2c-dance.ppm build/pictures/chord.ppm
	cp build/page-4-arp-bass-hold.ppm build/pictures/arp.ppm
	cp build/page-2d-bass-asked.ppm build/pictures/bass-asked.ppm
	python3 -I tools/ppm_to_png.py --scale 2 build/pictures/*.ppm
	cp build/pictures/*.png iris/img/
	python3 -I tools/thumb.py build/page-2c-dance.ppm iris/img/thumb.png 252 52 215 172 2

clean:
	rm -rf build
