#include <QtWidgets>

#include <cstdio>

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    app.setApplicationName("DMT Gallery · Qt Widgets");
    const QString flatpakId = qEnvironmentVariable("FLATPAK_ID");
    app.setDesktopFileName(flatpakId.isEmpty() ? "io.github.Neikon.DMT.Gallery.Widgets" : flatpakId);
    if (!flatpakId.isEmpty())
        app.setApplicationName(app.applicationName() + " (Flatpak)");
    QMainWindow window;
    window.setWindowTitle(app.applicationName());
    window.resize(784, 554);
    auto file = window.menuBar()->addMenu("&File");
    file->addAction(QIcon::fromTheme("document-new"), "New workspace");
    file->addAction(QIcon::fromTheme("document-open"), "Open workspace");
    file->addSeparator();
    file->addAction(QIcon::fromTheme("edit-delete"), "Remove workspace");
    auto view = window.menuBar()->addMenu("&View");
    view->addAction("Toggle compact view")->setCheckable(true);

    auto bar = window.addToolBar("Workspace");
    bar->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    bar->addAction(QIcon::fromTheme("go-previous"), "Back");
    bar->addAction(QIcon::fromTheme("go-next"), "Forward");
    bar->addSeparator();
    bar->addAction(QIcon::fromTheme("document-open"), "Open");

    auto center = new QWidget;
    auto layout = new QHBoxLayout(center);
    layout->setContentsMargins(18, 14, 18, 16);
    layout->setSpacing(18);
    window.setCentralWidget(center);

    auto nav = new QListWidget;
    nav->setMaximumWidth(174);
    nav->setIconSize(QSize(32, 32));
    nav->addItem(new QListWidgetItem(QIcon::fromTheme("folder"), "Projects"));
    nav->addItem(new QListWidgetItem(QIcon::fromTheme("folder"), "References"));
    nav->addItem(new QListWidgetItem(QIcon::fromTheme("folder"), "Archive"));
    nav->setCurrentRow(0);
    layout->addWidget(nav);

    auto main = new QWidget;
    auto mainLayout = new QVBoxLayout(main);
    mainLayout->setSpacing(12);
    auto heading = new QLabel("Workspace");
    auto font = heading->font();
    font.setPointSize(23);
    font.setWeight(QFont::DemiBold);
    heading->setFont(font);
    mainLayout->addWidget(heading);

    auto tabs = new QTabWidget;
    auto overview = new QWidget;
    auto page = new QVBoxLayout(overview);
    page->setContentsMargins(12, 12, 12, 12);
    page->setSpacing(12);
    auto settings = new QGroupBox("Project settings");
    auto form = new QFormLayout(settings);
    form->setSpacing(7);
    auto name = new QLineEdit("DMT design studies");
    name->addAction(QIcon::fromTheme("edit-find"), QLineEdit::LeadingPosition);
    form->addRow("Name", name);
    auto combo = new QComboBox;
    combo->addItems({"System accent", "Indigo", "Sage"});
    form->addRow("Accent", combo);
    auto slider = new QSlider(Qt::Horizontal);
    slider->setValue(65);
    form->addRow("Intensity", slider);
    auto check = new QCheckBox("Show quick actions");
    check->setChecked(true);
    form->addRow(QString(), check);
    auto count = new QSpinBox;
    count->setRange(1, 100);
    count->setValue(12);
    form->addRow("Items", count);
    auto profile = new QWidget;
    auto choices = new QHBoxLayout(profile);
    choices->setContentsMargins(0, 0, 0, 0);
    auto local = new QRadioButton("Local");
    local->setChecked(true);
    choices->addWidget(local);
    choices->addWidget(new QRadioButton("Shared"));
    choices->addStretch();
    form->addRow("Profile", profile);
    page->addWidget(settings);
    auto progress = new QProgressBar;
    progress->setValue(68);
    page->addWidget(progress);
    page->addStretch();
    auto buttons = new QHBoxLayout;
    auto toggle = new QPushButton("Pinned");
    toggle->setCheckable(true);
    toggle->setChecked(true);
    toggle->setToolTip("Keep this workspace pinned");
    buttons->addWidget(toggle);
    auto unavailable = new QPushButton("Unavailable");
    unavailable->setEnabled(false);
    buttons->addWidget(unavailable);
    buttons->addStretch();
    auto secondary = new QPushButton("Options");
    secondary->setMenu(file);
    buttons->addWidget(secondary);
    auto primary = new QPushButton("Save workspace");
    primary->setDefault(true);
    buttons->addWidget(primary);
    page->addLayout(buttons);
    tabs->addTab(overview, "Overview");
    auto history = new QWidget;
    auto historyLayout = new QVBoxLayout(history);
    auto table = new QTableWidget(24, 2);
    table->setHorizontalHeaderLabels({"Name", "Status"});
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setAlternatingRowColors(true);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    for (int row = 0; row < table->rowCount(); ++row) {
        table->setItem(row, 0, new QTableWidgetItem(QString("Workspace %1").arg(row + 1)));
        table->setItem(row, 1, new QTableWidgetItem(row % 3 == 0 ? "Draft" : "Ready"));
    }
    table->selectRow(2);
    historyLayout->addWidget(table);
    tabs->addTab(history, "History");
    mainLayout->addWidget(tabs);
    layout->addWidget(main, 1);
    window.statusBar()->showMessage("3 folders");
    QObject::connect(primary, &QPushButton::clicked, &window, [&] {
        QMessageBox::information(&window, "Workspace", "Workspace saved.");
    });
    QObject::connect(nav, &QListWidget::currentRowChanged, &window, [&](int row) {
        if (row >= 0)
            tabs->setCurrentIndex(row == 0 ? 0 : 1);
    });
    window.show();
    if (app.arguments().contains("--smoke")) {
        std::fprintf(stderr, "Display backend: %s · QStyle: %s\n",
                     qPrintable(app.platformName()), qPrintable(app.style()->name()));
        QTimer::singleShot(850, &app, &QCoreApplication::quit);
    }
    if (app.arguments().contains("--veil-combo"))
        QTimer::singleShot(600, combo, &QComboBox::showPopup);
    if (app.arguments().contains("--veil")) {
        QTimer::singleShot(400, &window, [&] {
            auto box = new QMessageBox(QMessageBox::Information, "Workspace", "Workspace saved.", QMessageBox::Ok, &window);
            box->setAttribute(Qt::WA_DeleteOnClose);
            box->open();
        });
    }
    if (app.arguments().contains("--exercise")) {
        QTimer::singleShot(350, &window, [&] { file->popup(QCursor::pos()); });
        QTimer::singleShot(850, file, &QMenu::hide);
        QTimer::singleShot(1050, &window, [&] { tabs->setCurrentIndex(1); });
        QTimer::singleShot(1350, &window, [&] { tabs->setCurrentIndex(0); });
        QTimer::singleShot(1650, &window, &QWidget::showMaximized);
        QTimer::singleShot(2300, &window, &QWidget::showNormal);
        QTimer::singleShot(3000, &window, &QWidget::showMinimized);
        QTimer::singleShot(3600, &window, &QWidget::showNormal);
        QTimer::singleShot(4300, &window, [&] {
            auto box = new QMessageBox(QMessageBox::Information, "Workspace", "Workspace saved.", QMessageBox::Ok, &window);
            box->setAttribute(Qt::WA_DeleteOnClose);
            box->open();
            QTimer::singleShot(500, box, &QMessageBox::accept);
        });
    }
    qInfo() << "style:" << app.style()->name() << "platform:" << app.platformName();
    return app.exec();
}
