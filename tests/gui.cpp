#include "../src/window.h"
#include <QtWidgets>
#include <memory>

int main(int argc, char **argv) {
  QApplication app(argc, argv);
  std::unique_ptr<QWidget> win(createWindow({}));
  win->resize(1360, 915);
  win->show();
  if (win->windowTitle() != "ASCIIGun" || win->windowIcon().isNull())
    return 4;
  auto button = [&](QString label) -> QPushButton * {
    for (auto *b : win->findChildren<QPushButton *>())
      if (b->accessibleName() == label)
        return b;
    qFatal("Missing action");
  };
  auto copy = button("Копировать");
  auto sync = [&] {
    QElapsedTimer clock;
    clock.start();
    do {
      app.processEvents();
      if (clock.elapsed() > 15000)
        qFatal("Renderer timed out");
      QThread::msleep(3);
    } while (!copy->isEnabled());
    app.processEvents();
  };
  sync();
  if (argc == 2 && !win->grab().save(QString::fromLocal8Bit(argv[1])))
    return 1;
  copy->click();
  auto lines = app.clipboard()->text().split('\n');
  if (lines.size() != 108 || lines.first().size() != 512)
    return 2;
  button("Оригинал")->click();
  button("100%")->click();
  QImage img(100, 50, QImage::Format_RGB32);
  img.fill(Qt::white);
  app.clipboard()->setImage(img);
  button("Вставить")->click();
  for (auto c : win->findChildren<QComboBox *>())
    if (c->itemData(0).toInt() == 4)
      c->setCurrentIndex(0);
  sync();
  copy->click();
  auto text = app.clipboard()->text();
  if (text.size() != 641 * 135 - 1 || text.contains(' ') ||
      text.count('\n') != 134)
    return 3;
  button("Сбросить")->click();
  sync();
  return 0;
}
