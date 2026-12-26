PREFIX ?= /usr
CXXFLAGS ?= -O3
QT := Qt6Widgets Qt6Concurrent
RCC ?= $(shell pkg-config --variable=libexecdir Qt6Core)/rcc
OBJECTS := build/resources.o build/render.o build/main.o build/window.o

build/asciigun: $(OBJECTS)
	$(CXX) $(LDFLAGS) -o $@ $^ $(shell pkg-config --libs $(QT))

build/%.o: src/%.cpp
	@mkdir -p build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -std=c++17 -Wall -Wextra -fPIC -MMD $(shell pkg-config --cflags $(QT)) -c $< -o $@

-include $(OBJECTS:.o=.d)

.PHONY: clean check install
check: build/asciigun build/gui-test
	QT_QPA_PLATFORM=offscreen ./build/gui-test
	QT_QPA_PLATFORM=offscreen tests/check.sh ./build/asciigun

install: build/asciigun
	install -Dm644 LICENSE NOTICE -t $(DESTDIR)$(PREFIX)/share/licenses/asciigun
	install -Dm755 $< $(DESTDIR)$(PREFIX)/bin/asciigun
	install -Dm644 data/asciigun.desktop $(DESTDIR)$(PREFIX)/share/applications/asciigun.desktop
	install -Dm644 data/asciigun.svg $(DESTDIR)$(PREFIX)/share/icons/hicolor/scalable/apps/asciigun.svg

clean:
	rm -rf build

build/gui-test: tests/gui.cpp build/resources.o build/render.o build/window.o
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -std=c++17 -fPIC $(shell pkg-config --cflags $(QT)) $(LDFLAGS) -o $@ $^ $(shell pkg-config --libs $(QT))

build/resources.o: LICENSE NOTICE data/resources.qrc data/default.jpg $(wildcard data/*.svg)
	@mkdir -p build
	$(RCC) data/resources.qrc -o build/resources.cpp
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -std=c++17 -fPIC -c build/resources.cpp -o $@
