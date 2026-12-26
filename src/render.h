#pragma once
#include <QImage>
#include <QPointF>
#include <array>

enum class ColorMode { Source, Mono, Solid, Gradient };
struct Gradient {
  enum Shape { Linear, Radial, Wave, Spiral };
  Shape shape = Linear;
  double angle = 0, bias = 1, twist = 1;
  QPointF center{.5, .5};
};
struct Colors {
  ColorMode mode = ColorMode::Gradient;
  QRgb solid = 0xffffad69;
  std::array<QRgb, 6> stops{0xffff65b1, 0xff9673ff, 0xff4ce6ff,
                            0xffffbc69, 0xfffd6464, 0xff55f2cd};
  int count = 4;
  Gradient gradient{Gradient::Wave, 3.39473, .81807, -5.28248, {.5, .58436}};
  bool paper = false;
};

struct Lettering {
  QString family = "DejaVu Sans Mono";
  QByteArray fileData;
  bool bold = true, braille = false, pixel = false;
};
bool loadTypeface(const QString &path, Lettering &type);

struct Options {
  Colors colors;
  QSize size{2560, 1080};
  int cell = 6, contrast = 138, brightness = -8, edge = 200, zoom = 100;
  bool fit = false, invert = false;
  QPointF offset;
  Lettering type;
};
struct Result {
  QImage png, original;
  QByteArray text;
};
// Preserve the bundled portrait framing without shifting user images.
inline QPointF demoOffset() { return {0, 104.0 / 555.0}; }
QImage demo();
QImage readImage(const QString &file, QString &error);
Result render(const QImage &image, Options options);
bool writeOutput(const Result &out, const QString &path, bool png,
                 QString &error);
