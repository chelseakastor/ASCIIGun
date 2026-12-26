PREFIX ?= /usr
CXXFLAGS ?= -O3
QT := Qt6Widgets Qt6Concurrent
OBJECTS := build/render.o build/main.o build/window.o

build/ascii-wide: $(OBJECTS)
	$(CXX) $(LDFLAGS) -o $@ $^ $(shell pkg-config --libs $(QT))

build/%.o: src/%.cpp
	@mkdir -p build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -std=c++17 -Wall -Wextra -fPIC -MMD $(shell pkg-config --cflags $(QT)) -c $< -o $@

-include $(OBJECTS:.o=.d)

.PHONY: clean check install
check: build/ascii-wide build/gui-test
	QT_QPA_PLATFORM=offscreen ./build/gui-test
	QT_QPA_PLATFORM=offscreen tests/check.sh ./build/ascii-wide

install: build/ascii-wide
	install -Dm755 $< $(DESTDIR)$(PREFIX)/bin/ascii-wide
	install -Dm644 data/ascii-wide.desktop $(DESTDIR)$(PREFIX)/share/applications/ascii-wide.desktop
	install -Dm644 data/ascii-wide.svg $(DESTDIR)$(PREFIX)/share/icons/hicolor/scalable/apps/ascii-wide.svg

clean:
	rm -rf build

build/gui-test: tests/gui.cpp build/render.o build/window.o
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -std=c++17 -fPIC $(shell pkg-config --cflags $(QT)) $(LDFLAGS) -o $@ $^ $(shell pkg-config --libs $(QT))
