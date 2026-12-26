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
  ColorMode mode = ColorMode::Source;
  QRgb solid = 0xffffad69;
  std::array<QRgb, 6> stops{0xff4ce6ff, 0xff9673ff, 0xffff65b1,
                            0xffffbc69, 0xfffd6464, 0xff55f2cd};
  int count = 4;
  Gradient gradient;
  bool paper = false;
};

struct Options {
  Colors colors;
  QSize size{2560, 1080};
  int cell = 4, contrast = 80, brightness = -25, edge = 200, zoom = 100;
  bool fit = false, invert = false;
  QPointF offset;
};
struct Result {
  QImage png, original;
  QByteArray text;
};
QImage demo();
QImage readImage(const QString &file, QString &error);
Result render(const QImage &image, Options options);
bool writeOutput(const Result &out, const QString &path, bool png,
                 QString &error);
