#pragma once
#include <QImage>
#include <QPointF>

struct Options {
  QSize size{2560, 1080};
  int cell = 4, palette = 0, contrast = 80, brightness = -25, edge = 200,
      zoom = 100;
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
