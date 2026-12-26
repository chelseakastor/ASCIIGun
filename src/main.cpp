#include "render.h"
#include "window.h"
#include <QApplication>
#include <QCommandLineParser>
#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>
#include <QTextStream>

// QFileInfo equality alone treats some distinct, nonexistent outputs as equal.
static QString destination(const QString &name) {
  if (name.isEmpty())
    return {};
  QFileInfo fi(name);
  if (fi.exists())
    return fi.canonicalFilePath();
  QString parent = fi.absoluteDir().canonicalPath();
  return parent.isEmpty() ? fi.absoluteFilePath()
                          : QDir(parent).filePath(fi.fileName());
}

int main(int argc, char **argv) {
  for (int i = 1; i < argc; i++) {
    QByteArray arg(argv[i]);
    if (arg == "--png" || arg == "--txt" || arg == "--help" ||
        arg == "--version" || arg == "-h" || arg == "-v" ||
        arg.startsWith("--png=") || arg.startsWith("--txt=")) {
      qputenv("QT_QPA_PLATFORM", "offscreen");
      break;
    }
  }
  QApplication app(argc, argv);
  app.setApplicationName("asciigun");
  app.setApplicationDisplayName("ASCIIGun");
  app.setApplicationVersion("1.1.0");
  app.setDesktopFileName("asciigun");
  QCommandLineParser p;
  p.setApplicationDescription("ASCIIGun • Конвертер изображений в ASCII. Без "
                              "параметров экспорта открывает окно.");
  p.addHelpOption();
  p.addVersionOption();
  p.addPositionalArgument(
      "image", "Входное изображение. Без файла используется демо.", "[image]");
  p.addOptions({{"png", "Записать изображение PNG.", "file"},
                {"txt", "Записать текст ASCII.", "file"},
                {"size", "Размер PNG в пикселях.", "WxH", "2560x1080"},
                {"cell", "Ширина знака в пикселях. Высота вдвое больше.",
                 "4|5|6|8|10", "5"},
                {"fit", "Вместить всё изображение вместо заполнения кадра."},
                {"color", "Вариант окраски PNG.",
                 "silver|source|green|amber|paper|ice", "silver"}});
  p.process(app);
  auto error = [](const QString &s) {
    QTextStream(stderr) << s << Qt::endl;
    return 1;
  };
  const auto args = p.positionalArguments();
  if (args.size() > 1)
    return error("Укажи одно изображение.");
  QString file = args.value(0);
  if (!p.isSet("txt") && !p.isSet("png")) {
    if (p.isSet("fit") || p.isSet("size") || p.isSet("cell") ||
        p.isSet("color"))
      return error("Для опций конвертации укажи --png или --txt.");
    auto window = createWindow(file);
    window->show();
    int code = app.exec();
    delete window;
    return code;
  }
  Options opt;
  auto m = QRegularExpression("^([0-9]{2,4})[xX]([0-9]{2,4})$")
               .match(p.value("size"));
  int w = m.captured(1).toInt(), h = m.captured(2).toInt();
  if (w < 32 || h < 32 || w > 7680 || h > 4320)
    return error("Размер должен быть от 32x32 до 7680x4320.");
  opt.size = QSize(w, h);
  opt.cell = p.value("cell").toInt();
  if (!QList<int>{4, 5, 6, 8, 10}.contains(opt.cell))
    return error("Недопустимый размер ячейки.");
  opt.palette =
      QStringList{"silver", "source", "green", "amber", "paper", "ice"}.indexOf(
          p.value("color"));
  if (opt.palette < 0)
    return error("Неизвестная палитра.");
  opt.fit = p.isSet("fit");
  auto png = p.value("png"), txt = p.value("txt");
  if ((p.isSet("png") && png.isEmpty()) || (p.isSet("txt") && txt.isEmpty()))
    return error("Укажи имя файла.");
  if (!png.isEmpty() && !txt.isEmpty() && destination(png) == destination(txt))
    return error("Для PNG и TXT нужны разные пути.");
  if (!file.isEmpty() && (destination(file) == destination(png) ||
                          destination(file) == destination(txt)))
    return error("Выбери другое имя для результата.");
  QString err;
  auto image = file.isEmpty() ? demo() : readImage(file, err);
  if (image.isNull())
    return error(err);
  auto result = render(image, opt);
  if (!png.isEmpty() && !writeOutput(result, png, true, err))
    return error(err);
  if (!txt.isEmpty() && !writeOutput(result, txt, false, err))
    return error(err);
  return 0;
}
