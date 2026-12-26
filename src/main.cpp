#include "language.h"
#include "render.h"
#include "window.h"
#include <QApplication>
#include <QColor>
#include <QCommandLineParser>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFontDatabase>
#include <QMap>
#include <QRegularExpression>
#include <QTextStream>
#include <algorithm>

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
#ifdef Q_OS_WIN
  QFontDatabase::addApplicationFont(":/DejaVuSansMono.ttf");
  QFontDatabase::addApplicationFont(":/DejaVuSansMono-Bold.ttf");
#endif
  app.setApplicationName("asciigun");
  app.setApplicationDisplayName("ASCIIGun");
  app.setApplicationVersion("1.6.0");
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
       {"braille", t("Узоры Брайля в PNG и UTF-8.",
                     "Use Braille patterns for PNG and UTF-8 text.")},
       {"regular", t("Обычный шрифт или мелкие точки.",
                     "Use regular type or smaller dots.")},
       {"typeface",
        t("Семейство, Pixel или файл TTF/OTF.",
          "Font family, Pixel or a TTF/OTF path."),
        "font"},
       {"invert",
        t("Инвертировать яркость символов.", "Invert character brightness.")},
       {"fit", t("Вместить всё изображение вместо заполнения кадра.",
                 "Fit the entire image inside the frame.")},
       {"color",
        t("Цвет PNG: source, mono, gradient, один HEX или 2–6 через запятую.",
          "PNG color: source, mono, gradient, one hex color or 2–6 "
          "comma-separated colors."),
        "palette", "gradient"}});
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
    if (p.isSet("typeface") || p.isSet("regular") || p.isSet("braille") ||
        p.isSet("invert") || p.isSet("fit") || p.isSet("size") ||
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
  opt.type.bold = !p.isSet("regular");
  opt.type.braille = p.isSet("braille");
  const auto font = p.value("typeface");
  if (p.isSet("typeface")) {
    if (opt.type.braille)
      return error(t("Выбери шрифт или Брайль.",
                     "Choose either a typeface or Braille."));
    if (font == "Pixel")
      opt.type.pixel = true;
    else if (QFontDatabase::families().contains(font))
      opt.type.family = font;
    else if (!loadTypeface(font, opt.type))
      return error(t("Шрифт недоступен.", "Font unavailable."));
  }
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
  const auto color = p.value("color").trimmed().toLower();
  const QMap<QString, QRgb> legacy{{"silver", 0xffe6f0ff},
                                   {"green", 0xff78ffa3},
                                   {"amber", 0xffffbf63},
                                   {"paper", 0xff0a0c11},
                                   {"ice", 0xff89caff}};
  auto &colors = opt.colors;
  if (color == "mono")
    colors.mode = ColorMode::Mono;
  else if (color == "source")
    colors.mode = ColorMode::Source;
  else if (legacy.contains(color)) {
    colors.mode = ColorMode::Solid;
    colors.solid = legacy.value(color);
    colors.paper = color == "paper";
  } else if (color != "gradient") {
    colors.gradient = Gradient{};
    const auto parts = color.split(',');
    if (parts.size() > 6)
      return error(t("Максимум 6 цветов.", "Use at most 6 colors."));
    const QRegularExpression hex("^#[0-9a-f]{6}$");
    for (int i = 0; i < parts.size(); i++) {
      const QString part = parts.at(i).trimmed();
      if (!hex.match(part).hasMatch())
        return error(t("Неизвестный цвет. Используй #RRGGBB.",
                       "Invalid color. Use #RRGGBB."));
      colors.stops[i] = QColor(part).rgb();
    }
    colors.mode = parts.size() == 1 ? ColorMode::Solid : ColorMode::Gradient;
    colors.solid = colors.stops[0];
    colors.count = std::max(2, int(parts.size()));
  }
  opt.invert = p.isSet("invert");
  opt.fit = p.isSet("fit");
  auto png = p.value("png"), txt = p.value("txt");
  if ((p.isSet("png") && png.isEmpty()) || (p.isSet("txt") && txt.isEmpty()))
    return error(t("Укажи имя файла.", "Specify a file name."));
  if (!png.isEmpty() && !txt.isEmpty() && destination(png) == destination(txt))
    return error(t("Для PNG и TXT нужны разные пути.",
                   "Use separate paths for PNG and TXT."));
  if (!opt.type.fileData.isEmpty() && (destination(font) == destination(png) ||
                                       destination(font) == destination(txt)))
    return error(
        t("Нельзя перезаписать шрифт.", "Cannot overwrite the font file."));
  if (!file.isEmpty() && (destination(file) == destination(png) ||
                          destination(file) == destination(txt)))
    return error(t("Выбери другое имя для результата.",
                   "Choose a different output file name."));
  QString err;
  if (file.isEmpty() && !opt.fit)
    opt.offset = demoOffset();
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
