#pragma once
#include "language.h"
#include <QtWidgets>

// Entries 0 and 1 are dynamic. Fixed presets retain their numeric QSize data.
class ResolutionBox : public QComboBox {
  const Language &t;
  int chosen = 0;
  static constexpr int Auto = 0, Custom = 1;
  QMetaObject::Connection geometry, dpi;
  QPointer<QScreen> watched;
  QSize detected{2560, 1080};
  static QString dimensions(QSize size) {
    return QString("%1 × %2").arg(size.width()).arg(size.height());
  }
  static bool supported(QSize s) {
    return s.width() >= 32 && s.height() >= 32 && s.width() <= 7680 &&
           s.height() <= 4320;
  }
  void editSize() {
    QDialog d(this);
    d.setObjectName("sizeDialog");
    d.setWindowTitle(t("Своё разрешение", "Custom resolution"));
    d.setMinimumWidth(350);
    auto layout = new QVBoxLayout(&d);
    layout->setContentsMargins(20, 18, 20, 18);
    layout->setSpacing(14);
    auto fields = new QHBoxLayout;
    layout->addLayout(fields);
    auto start = itemData(Custom).toSize();
    if (!supported(start))
      start = itemData(chosen).toSize();
    auto input = [&](QString label, int initial, int maximum, QString name) {
      auto col = new QVBoxLayout;
      fields->addLayout(col);
      col->addWidget(new QLabel(label));
      auto spin = new QSpinBox;
      spin->setLocale(QLocale::c());
      spin->setRange(32, maximum);
      spin->setValue(initial);
      spin->setAccessibleName(label);
      spin->setObjectName(name);
      spin->setButtonSymbols(QAbstractSpinBox::NoButtons);
      col->addWidget(spin);
      return spin;
    };
    auto w = input(t("Ширина, px", "Width, px"), start.width(), 7680, "width");
    auto h =
        input(t("Высота, px", "Height, px"), start.height(), 4320, "height");
    auto limits = new QLabel(t("От 32 × 32 до 7680 × 4320 пикселей",
                               "32 × 32 to 7680 × 4320 pixels"));
    limits->setObjectName("muted");
    layout->addWidget(limits);
    auto buttons = new QDialogButtonBox;
    buttons->addButton(t("Отмена", "Cancel"), QDialogButtonBox::RejectRole);
    auto ok = buttons->addButton(t("Применить", "Apply"),
                                 QDialogButtonBox::AcceptRole);
    ok->setObjectName("primary");
    ok->setDefault(true);
    layout->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::rejected, &d, &QDialog::reject);
    connect(buttons, &QDialogButtonBox::accepted, &d, &QDialog::accept);
    auto validate = [=] {
      ok->setEnabled(w->hasAcceptableInput() && h->hasAcceptableInput());
    };
    for (auto spin : {w, h})
      connect(spin->findChild<QLineEdit *>(), &QLineEdit::textChanged, &d,
              validate);
    w->setFocus();
    w->selectAll();
    if (d.exec() != QDialog::Accepted)
      return;
    QSize size(w->value(), h->value());
    setItemData(Custom, size);
    preferences().setValue("customSize", size);
    translate();
    select(Custom);
  }
  void select(int idx) {
    chosen = idx;
    setCurrentIndex(idx);
    preferences().setValue("resolution", idx == Auto ? "auto"
                                         : idx == Custom
                                             ? "custom"
                                             : dimensions(output()));
    if (changed)
      changed();
  }

public:
  std::function<void()> changed;
  QSize output() const { return itemData(chosen).toSize(); }
  ResolutionBox(const Language &lang) : t(lang) {
    setObjectName("resolution");
    setSizeAdjustPolicy(AdjustToMinimumContentsLengthWithIcon);
    setMinimumContentsLength(12);
    addItem("", QSize(2560, 1080));
    const auto custom = preferences().value("customSize").toSize();
    addItem("", supported(custom) ? custom : QSize());
    insertSeparator(2);
    for (auto sz : {QSize(2560, 1080), QSize(3440, 1440), QSize(3840, 1600),
                    QSize(5120, 2160), QSize(1920, 1080), QSize(2560, 1440),
                    QSize(3840, 2160), QSize(1080, 1920), QSize(1080, 1080)})
      addItem(dimensions(sz), sz);
    auto last = preferences().value("resolution", "auto").toString();
    if (last == "custom" && supported(custom))
      chosen = Custom;
    else if (findText(last) >= 3)
      chosen = findText(last);
    setCurrentIndex(chosen);
    translate();
    connect(this, &QComboBox::activated, this, [this](int idx) {
      if (idx == Custom) {
        setCurrentIndex(chosen);
        editSize();
      } else if (idx != chosen)
        select(idx);
    });
  }
  void translate() {
    setItemText(Auto,
                (supported(detected) ? t("Авто", "Auto")
                                     : t("Вне диапазона", "Out of range")) +
                    "  ·  " + dimensions(detected));
    auto size = itemData(Custom).toSize();
    setItemText(Custom,
                supported(size)
                    ? t("Своё", "Custom") + "  ·  " + dimensions(size) + "…"
                    : t("Своё разрешение…", "Custom resolution…"));
    setItemData(
        Auto,
        t("По монитору с окном ASCIIGun", "Use the monitor showing ASCIIGun"),
        Qt::ToolTipRole);
  }
  void updateScreen() {
    auto current = window()->screen();
    if (!current)
      return;
    if (current != watched) {
      disconnect(geometry);
      disconnect(dpi);
      watched = current;
      geometry = connect(current, &QScreen::geometryChanged, this,
                         [this] { updateScreen(); });
      dpi = connect(current, &QScreen::logicalDotsPerInchChanged, this,
                    [this] { updateScreen(); });
    }
    const auto handle = window()->windowHandle();
    const qreal factor = handle && handle->screen() == current
                             ? handle->devicePixelRatio()
                             : current->devicePixelRatio();
    const auto pixels = current->size() * factor;
    if (pixels == detected)
      return;
    detected = pixels;
    if (auto model = qobject_cast<QStandardItemModel *>(this->model()))
      model->item(Auto)->setEnabled(supported(pixels));
    translate();
    if (!supported(pixels)) {
      if (chosen == Auto)
        select(3);
      return;
    }
    setItemData(Auto, pixels);
    if (chosen == Auto && changed)
      changed();
  }
};
