#include "language.h"
#include "render.h"
#include "window.h"
#include <QApplication>
#include <QCommandLineParser>
#include <QDir>
#include <QFile>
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
        arg == "--license" || arg == "--version" || arg == "-h" ||
        arg == "-v" || arg.startsWith("--png=") || arg.startsWith("--txt=")) {
      qputenv("QT_QPA_PLATFORM", "offscreen");
      break;
    }
  }
  QApplication app(argc, argv);
  app.setApplicationName("asciigun");
  app.setApplicationDisplayName("ASCIIGun");
  app.setApplicationVersion("1.3.1");
  app.setDesktopFileName("asciigun");
  QString code = savedLanguage();
  const auto argsList = app.arguments();
  for (int n = 1; n < argsList.size(); n++) {
    if (argsList[n] == "--")
      break;
    if (argsList[n] == "--lang")
      code = argsList.value(n + 1);
    if (argsList[n].startsWith("--lang="))
      code = argsList[n].mid(7);
  }
  Language t;
  t.set(code);
  QCommandLineParser p;
  p.addOption({"lang",
               t("Язык интерфейса и справки.", "Interface and help language."),
               "ru|en"});
  p.setApplicationDescription(t("ASCIIGun • Конвертер изображений в ASCII. Без "
                                "параметров экспорта открывает окно.",
                                "ASCIIGun • Convert images to ASCII art. Opens "
                                "the editor unless an export path is given."));
  p.addOption({"license", t("Показать лицензию и сведения об иллюстрации.",
                            "Show license and artwork notice.")});
  p.addHelpOption();
  p.addVersionOption();
  p.addPositionalArgument("image",
                          t("Входное изображение. Без файла используется демо.",
                            "Source image. Omit to use the demo."),
                          "[image]");
  p.addOptions(
      {{"png", t("Записать изображение PNG.", "Write a PNG image."), "file"},
       {"txt", t("Записать текст ASCII.", "Write plain ASCII text."), "file"},
       {"size", t("Размер PNG в пикселях.", "PNG dimensions in pixels."), "WxH",
        "2560x1080"},
       {"cell",
        t("Ширина знака в пикселях. Высота вдвое больше.",
          "Cell width in pixels. Height is twice the width."),
        "4|5|6|8|10", QString::number(Options{}.cell)},
       {"invert",
        t("Инвертировать яркость символов.", "Invert character brightness.")},
       {"fit", t("Вместить всё изображение вместо заполнения кадра.",
                 "Fit the entire image inside the frame.")},
       {"color", t("Вариант окраски PNG.", "PNG color palette."),
        "silver|source|green|amber|paper|ice", "silver"}});
  p.process(app);
  auto error = [](const QString &s) {
    QTextStream(stderr) << s << Qt::endl;
    return 1;
  };
  if (code != "ru" && code != "en")
    return error(t("Выбери ru или en.", "Choose ru or en."));
  if (p.isSet("license")) {
    QTextStream out(stdout);
    for (const auto path : {":/LICENSE", ":/NOTICE"}) {
      QFile f(path);
      if (!f.open(QIODevice::ReadOnly))
        return error(f.errorString());
      out << QString::fromUtf8(f.readAll()) << Qt::endl;
    }
    return 0;
  }
  const auto args = p.positionalArguments();
  if (args.size() > 1)
    return error(t("Укажи одно изображение.", "Specify one image."));
  QString file = args.value(0);
  if (!p.isSet("txt") && !p.isSet("png")) {
    if (p.isSet("invert") || p.isSet("fit") || p.isSet("size") ||
        p.isSet("cell") || p.isSet("color"))
      return error(t("Для опций конвертации укажи --png или --txt.",
                     "Use --png or --txt for conversion options."));
    t.detach();
    auto window = createWindow(file, code);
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
    return error(t("Размер должен быть от 32x32 до 7680x4320.",
                   "Size must be between 32x32 and 7680x4320."));
  opt.size = QSize(w, h);
  opt.cell = p.value("cell").toInt();
  if (!QList<int>{4, 5, 6, 8, 10}.contains(opt.cell))
    return error(t("Недопустимый размер ячейки.", "Invalid cell size."));
  opt.palette =
      QStringList{"silver", "source", "green", "amber", "paper", "ice"}.indexOf(
          p.value("color"));
  if (opt.palette < 0)
    return error(t("Неизвестная палитра.", "Unknown palette."));
  opt.invert = p.isSet("invert");
  opt.fit = p.isSet("fit");
  auto png = p.value("png"), txt = p.value("txt");
  if ((p.isSet("png") && png.isEmpty()) || (p.isSet("txt") && txt.isEmpty()))
    return error(t("Укажи имя файла.", "Specify a file name."));
  if (!png.isEmpty() && !txt.isEmpty() && destination(png) == destination(txt))
    return error(t("Для PNG и TXT нужны разные пути.",
                   "Use separate paths for PNG and TXT."));
  if (!file.isEmpty() && (destination(file) == destination(png) ||
                          destination(file) == destination(txt)))
    return error(t("Выбери другое имя для результата.",
                   "Choose a different output file name."));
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
