#pragma once
#include <QCoreApplication>
#include <QLibraryInfo>
#include <QLocale>
#include <QSettings>
#include <QTranslator>

inline QSettings preferences() {
  return QSettings(QSettings::IniFormat, QSettings::UserScope, "ASCIIGun",
                   "ASCIIGun");
}

inline QString savedLanguage() {
  auto value = preferences().value("uiLanguage", "en").toString();
  return value == "ru" ? "ru" : "en";
}

// Keep the Qt catalog alive while dialogs and command-line help are in use.
class Language {
  QTranslator qt;

public:
  bool english = true;
  void detach() {
    if (!qt.isEmpty())
      QCoreApplication::removeTranslator(&qt);
  }
  void set(QString code) {
    english = code == "en";
    QLocale::setDefault(QLocale(english ? "en_US" : "ru_RU"));
    detach();
    if (!english && qt.load("qtbase_ru",
                            QLibraryInfo::path(QLibraryInfo::TranslationsPath)))
      QCoreApplication::installTranslator(&qt);
  }
  QString operator()(const char *ru, const char *en) const {
    return QString::fromUtf8(english ? en : ru);
  }
};
