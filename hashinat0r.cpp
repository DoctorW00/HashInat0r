#include "hashinat0r.h"
#include "ui_hashinat0r.h"

#include <QFileDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QClipboard>
#include <QGuiApplication>
#include <QStyleHints>
#include <QStyle>
#include <QMouseEvent>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QMimeData>
#include <QFileInfo>
#include <QFontDatabase>
#include <QMessageBox>
#include <QMenuBar>
#include <QMap>
#include <QSettings>

HashInat0r::HashInat0r(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::HashInat0r)
    , m_job(new ChecksumJob(this))
{
    ui->setupUi(this);
    setupMenuBar();

    setAcceptDrops(true);
    ui->progressBar->setVisible(false);

    applyTheme();
    connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged,
            this, [this](Qt::ColorScheme) { applyTheme(); });

    setupDynamicHashGroups();
    updateStartStopButtonState();

    connect(ui->btnOpenFile, &QPushButton::clicked, this, &HashInat0r::onOpenFileClicked);
    connect(ui->btnStartStop, &QPushButton::clicked, this, &HashInat0r::onStartStopClicked);
    connect(ui->btnCopyAll, &QPushButton::clicked, this, &HashInat0r::onCopyAllClicked);

    connect(m_job, &ChecksumJob::progress, this,
            [this](const QString &, qint64 done, qint64 total) {
                const int percent = total > 0 ? int(done * 100 / total) : 100;
                ui->progressBar->setValue(percent);
                ui->progressBar->setVisible(percent < 100);
            });

    connect(m_job, &ChecksumJob::finished, this,
            [this](const QString &, const QHash<QString, QString> &sums) {
                setRunningState(false);
                ui->btnCopyAll->setEnabled(!sums.isEmpty());

                for (auto it = sums.constBegin(); it != sums.constEnd(); ++it) {
                    if (m_hashRows.contains(it.key())) {
                        m_hashRows[it.key()].lineEdit->setText(it.value());
                    }
                }
                ui->statusbar->showMessage("Berechnung abgeschlossen.", 3000);
            });

    connect(m_job, &ChecksumJob::error, this,
            [this](const QString &path, const QString &message) {
                setRunningState(false);
                if (message == "Berechnung abgebrochen.") {
                    ui->statusbar->showMessage(message, 3000);
                } else {
                    QMessageBox::warning(this, "Fehler",
                                         QString("Datei: %1\nMeldung: %2").arg(path, message));
                }
            });

}

HashInat0r::~HashInat0r()
{
    QSettings settings("HashInat0r", "Config");
    for (auto it = m_hashRows.constBegin(); it != m_hashRows.constEnd(); ++it) {
        settings.setValue("Algos/" + it.key(), it.value().checkBox->isChecked());
    }
    delete ui;
}

void HashInat0r::applyTheme()
{
    const bool isDark = (QGuiApplication::styleHints()->colorScheme() == Qt::ColorScheme::Dark);

    const QString bgMain       = isDark ? "#0B0E14" : "#F0F4F8";
    const QString bgPanel      = isDark ? "#131822" : "#FFFFFF";
    const QString bgInput      = isDark ? "#090C10" : "#F8FAFC";
    const QString bgDisabled   = isDark ? "#0D1017" : "#E2E8F0";
    const QString borderSubtle = isDark ? "#1E293B" : "#CBD5E1";
    const QString textMain     = isDark ? "#E2E8F0" : "#0F172A";
    const QString textDim      = isDark ? "#475569" : "#94A3B8";
    const QString accentCyan   = isDark ? "#00F0FF" : "#0284C7";
    const QString accentHover  = isDark ? "#38F6FF" : "#0369A1";
    const QString accentText   = isDark ? "#05080C" : "#FFFFFF";
    const QString accentPink   = isDark ? "#FF0055" : "#E11D48";

    const QString qss = QString(R"(
        QMainWindow, QWidget#centralwidget, QWidget#scrollAreaWidgetContents {
            background-color: %1;
            color: %5;
            font-family: "Segoe UI", "Inter", "Roboto", sans-serif;
        }

        /* ProgressBar im Neon-Look */
        QProgressBar {
            border: none;
            background-color: %2;
            color: %5;
            font-weight: bold;
            font-size: 11px;
        }
        QProgressBar::chunk {
            background-color: qlineargradient(x1:0, y1:0, x2:1, y2:0,
                                              stop:0 %7, stop:1 %10);
        }

        /* GroupBox als moderne Cyber-Cards */
        QGroupBox {
            background-color: %2;
            border: 1px solid %4;
            border-radius: 6px;
            margin-top: 14px;
            padding: 14px 10px 10px 10px;
            font-weight: bold;
        }
        QGroupBox::title {
            subcontrol-origin: margin;
            subcontrol-position: top left;
            left: 12px;
            padding: 2px 8px;
            background-color: %1;
            border: 1px solid %7;
            border-radius: 4px;
            color: %7;
            letter-spacing: 1px;
        }

        /* Eingabe- & Hash-Felder */
        QLineEdit {
            background-color: %3;
            border: 1px solid %4;
            border-radius: 4px;
            padding: 5px 8px;
            color: %5;
            selection-background-color: %7;
            selection-color: %9;
        }
        QLineEdit:hover:enabled {
            border: 1px solid %7;
        }
        QLineEdit:disabled {
            background-color: %11;
            border: 1px solid %11;
            color: %6;
        }

        /* Standard-Buttons */
        QPushButton {
            background-color: %2;
            border: 1px solid %4;
            border-radius: 4px;
            padding: 6px 14px;
            color: %5;
            font-weight: 600;
        }
        QPushButton:hover:enabled {
            border: 1px solid %7;
            color: %7;
        }
        QPushButton:pressed:enabled {
            background-color: %4;
        }
        QPushButton:disabled {
            color: %6;
            border-color: %11;
            background-color: %11;
        }

        /* Primärer Start/Stop-Button */
        QPushButton#btnStartStop[running="false"]:enabled {
            background-color: %7;
            border: 1px solid %7;
            color: %9;
            font-weight: bold;
            letter-spacing: 0.5px;
        }
        QPushButton#btnStartStop[running="false"]:hover:enabled {
            background-color: %8;
            border-color: %8;
        }
        QPushButton#btnStartStop[running="true"] {
            background-color: %10;
            border: 1px solid %10;
            color: #FFFFFF;
            font-weight: bold;
        }

        /* Labels & StatusBar */
        QLabel {
            color: %5;
        }
        QStatusBar {
            background-color: %2;
            color: %7;
            border-top: 1px solid %4;
        }

        /* Custom Checkboxen ohne externe Grafiken */
        QCheckBox::indicator {
            width: 16px;
            height: 16px;
            border-radius: 3px;
            border: 1px solid %4;
            background-color: %3;
        }
        QCheckBox::indicator:hover {
            border: 1px solid %7;
        }
        QCheckBox::indicator:checked {
            background-color: %7;
            border: 1px solid %7;
        }
        QCheckBox::indicator:disabled {
            background-color: %11;
            border-color: %11;
        }

        /* Moderne schmale Scrollbar */
        QScrollBar:vertical {
            border: none;
            background: %1;
            width: 8px;
            margin: 0px;
        }
        QScrollBar::handle:vertical {
            background: %4;
            border-radius: 4px;
            min-height: 25px;
        }
        QScrollBar::handle:vertical:hover {
            background: %7;
        }
        QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical {
            height: 0px;
        }
        QMenuBar {
            background-color: %2;
            color: %5;
            border-bottom: 1px solid %4;
        }
        QMenuBar::item:selected {
            background-color: %4;
            color: %7;
        }
        QMenu {
            background-color: %2;
            color: %5;
            border: 1px solid %7;
        }
        QMenu::item:selected {
            background-color: %7;
            color: %9;
        }
        QToolTip {
            background-color: %2;
            color: %5;
            border: 1px solid %7;
            border-radius: 4px;
            padding: 4px 8px;
        }
    )").arg(bgMain, bgPanel, bgInput, borderSubtle, textMain, textDim,
                                 accentCyan, accentHover, accentText, accentPink, bgDisabled);

    this->setStyleSheet(qss);
}

QString HashInat0r::determineGroupName(const QString &algorithm) const
{
    if (algorithm.startsWith("BLAKE")) return "BLAKE";
    if (algorithm.startsWith("MD")) return "MD4 / MD5";
    if (algorithm.startsWith("SHA") || algorithm.startsWith("REALSHA")) return "SHA";
    if (algorithm.startsWith("KECCAK")) return "KECCAK";
    return "SONSTIGE (CRC / XXH)";
}

void HashInat0r::setupDynamicHashGroups()
{
    QSettings settings("HashInat0r", "Config");
    QMap<QString, QStringList> groupedAlgos;

    for (const QString &algo : ChecksumJob::availableAlgorithms()) {
        groupedAlgos[determineGroupName(algo)].append(algo);
    }

    QFont monoFont = QFontDatabase::systemFont(QFontDatabase::FixedFont);

    for (auto it = groupedAlgos.constBegin(); it != groupedAlgos.constEnd(); ++it) {
        auto *groupBox = new QGroupBox(it.key(), this);
        groupBox->setToolTip("Doppelklick zum An-/Abwählen aller Algorithmen dieser Gruppe");
        groupBox->installEventFilter(this);

        auto *formLayout = new QFormLayout(groupBox);
        formLayout->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
        formLayout->setVerticalSpacing(8);

        QList<QCheckBox*> groupBoxesList;

        for (const QString &algo : it.value()) {
            auto *rowWidget = new QWidget(groupBox);
            auto *rowLayout = new QHBoxLayout(rowWidget);
            rowLayout->setContentsMargins(0, 0, 0, 0);
            rowLayout->setSpacing(8);

            auto *lineEdit = new QLineEdit(rowWidget);
            lineEdit->setReadOnly(true);
            lineEdit->setFont(monoFont);
            lineEdit->setPlaceholderText("—");
            lineEdit->setToolTip("Klicken, um diesen Hash in die Zwischenablage zu kopieren");
            lineEdit->setCursor(Qt::PointingHandCursor);
            lineEdit->installEventFilter(this);

            auto *checkBox = new QCheckBox(rowWidget);
            checkBox->setToolTip("Algorithmus bei Berechnung berücksichtigen");

            const bool isChecked = settings.value("Algos/" + algo, true).toBool();
            checkBox->setChecked(isChecked);
            lineEdit->setEnabled(isChecked);

            connect(checkBox, &QCheckBox::toggled, this, [this, lineEdit](bool checked) {
                lineEdit->setEnabled(checked);
                updateStartStopButtonState();
            });

            rowLayout->addWidget(lineEdit);
            rowLayout->addWidget(checkBox);

            formLayout->addRow(algo, rowWidget);

            m_hashRows.insert(algo, {lineEdit, checkBox});
            groupBoxesList.append(checkBox);
        }

        m_groupCheckBoxes.insert(groupBox, groupBoxesList);
        ui->groupsContainerLayout->addWidget(groupBox);
    }

    ui->groupsContainerLayout->addStretch();
}

bool HashInat0r::eventFilter(QObject *watched, QEvent *event)
{
    if (event->type() == QEvent::MouseButtonRelease) {
        if (auto *lineEdit = qobject_cast<QLineEdit*>(watched)) {
            if (lineEdit->isEnabled() && !lineEdit->text().isEmpty()) {
                lineEdit->selectAll();
                QGuiApplication::clipboard()->setText(lineEdit->text());
                ui->statusbar->showMessage("Hash in die Zwischenablage kopiert!", 2500);
            }
        }
    }
    else if (event->type() == QEvent::MouseButtonDblClick) {
        if (auto *groupBox = qobject_cast<QGroupBox*>(watched)) {
            if (m_groupCheckBoxes.contains(groupBox)) {
                const auto &boxes = m_groupCheckBoxes[groupBox];
                bool anyUnchecked = false;
                for (QCheckBox *cb : boxes) {
                    if (!cb->isChecked()) {
                        anyUnchecked = true;
                        break;
                    }
                }
                for (QCheckBox *cb : boxes) {
                    cb->setChecked(anyUnchecked);
                }
                return true;
            }
        }
    }

    return QMainWindow::eventFilter(watched, event);
}

void HashInat0r::dragEnterEvent(QDragEnterEvent *event)
{
    if (!m_isRunning && event->mimeData()->hasUrls()) {
        const QList<QUrl> urls = event->mimeData()->urls();
        if (!urls.isEmpty() && QFileInfo(urls.first().toLocalFile()).isFile()) {
            event->acceptProposedAction();
        }
    }
}

void HashInat0r::dropEvent(QDropEvent *event)
{
    if (m_isRunning) return;

    const QList<QUrl> urls = event->mimeData()->urls();
    if (!urls.isEmpty()) {
        const QString filePath = urls.first().toLocalFile();
        if (QFileInfo(filePath).isFile()) {
            selectFile(filePath);
        }
    }
}

void HashInat0r::onOpenFileClicked()
{
    const QString filePath = QFileDialog::getOpenFileName(this, "Datei für Hash-Berechnung auswählen");
    if (!filePath.isEmpty()) {
        selectFile(filePath);
    }
}

void HashInat0r::selectFile(const QString &filePath)
{
    ui->lineEditFile->setText(filePath);
    ui->btnCopyAll->setEnabled(false);

    for (auto &row : m_hashRows) {
        row.lineEdit->clear();
    }

    updateStartStopButtonState();
    ui->statusbar->showMessage("Datei ausgewählt. Bereit zum Starten.", 3000);
}

void HashInat0r::onStartStopClicked()
{
    if (m_isRunning) {
        ui->btnStartStop->setEnabled(false);
        ui->statusbar->showMessage("Breche Berechnung ab...");
        m_job->cancel();
        return;
    }

    const QString filePath = ui->lineEditFile->text();
    if (filePath.isEmpty() || !QFileInfo::exists(filePath)) {
        return;
    }

    QStringList selectedAlgos;
    for (auto it = m_hashRows.constBegin(); it != m_hashRows.constEnd(); ++it) {
        it.value().lineEdit->clear();
        if (it.value().checkBox->isChecked()) {
            selectedAlgos.append(it.key());
        }
    }

    if (selectedAlgos.isEmpty()) {
        return;
    }

    setRunningState(true);
    ui->statusbar->showMessage("Berechne ausgewählte Hashes...");
    m_job->start(filePath, selectedAlgos);
}

void HashInat0r::setRunningState(bool running)
{
    m_isRunning = running;

    ui->progressBar->setValue(0);
    ui->progressBar->setVisible(running);
    ui->btnOpenFile->setEnabled(!running);
    setAcceptDrops(!running);

    if (running) {
        ui->btnCopyAll->setEnabled(false);
    }

    for (auto &row : m_hashRows) {
        row.checkBox->setEnabled(!running);
    }

    updateStartStopButtonState();
}

void HashInat0r::updateStartStopButtonState()
{
    ui->btnStartStop->setProperty("running", m_isRunning);
    ui->btnStartStop->style()->unpolish(ui->btnStartStop);
    ui->btnStartStop->style()->polish(ui->btnStartStop);

    if (m_isRunning) {
        ui->btnStartStop->setText("STOP");
        ui->btnStartStop->setEnabled(true);
        return;
    }

    ui->btnStartStop->setText("START");

    bool hasFile = !ui->lineEditFile->text().isEmpty();
    bool hasSelection = false;
    for (const auto &row : m_hashRows) {
        if (row.checkBox->isChecked()) {
            hasSelection = true;
            break;
        }
    }

    ui->btnStartStop->setEnabled(hasFile && hasSelection);
}

void HashInat0r::onCopyAllClicked()
{
    QStringList allResults;
    for (const QString &algo : ChecksumJob::availableAlgorithms()) {
        if (m_hashRows.contains(algo)) {
            const HashRow &row = m_hashRows[algo];
            if (row.checkBox->isChecked() && !row.lineEdit->text().isEmpty()) {
                allResults.append(QString("%1: %2").arg(algo, row.lineEdit->text()));
            }
        }
    }

    if (!allResults.isEmpty()) {
        QGuiApplication::clipboard()->setText(allResults.join("\n"));
        ui->statusbar->showMessage("Alle aktiven Ergebnisse in die Zwischenablage kopiert!", 2500);
    }
}

void HashInat0r::openFileFromExternal(const QString &filePath, const QString &singleAlgorithm)
{
    selectFile(filePath);

    if (!singleAlgorithm.isEmpty() && m_hashRows.contains(singleAlgorithm)) {
        for (auto it = m_hashRows.begin(); it != m_hashRows.end(); ++it) {
            it.value().checkBox->setChecked(it.key() == singleAlgorithm);
        }
        onStartStopClicked();
    }
}

void HashInat0r::setupMenuBar()
{
    QMenu *optionsMenu = menuBar()->addMenu("Optionen");

    auto *contextAction = new QAction("Im Datei-Kontextmenü integrieren", this);
    contextAction->setCheckable(true);
    contextAction->setChecked(isContextMenuRegistered());
    contextAction->setToolTip("Fügt 'Mit HashInat0r öffnen' zum Rechtsklick-Menü von Dateien hinzu");

    connect(contextAction, &QAction::toggled, this, &HashInat0r::onToggleContextMenu);
    optionsMenu->addAction(contextAction);
}

bool HashInat0r::isContextMenuRegistered() const
{
#if defined(Q_OS_WIN)
    QSettings reg("HKEY_CURRENT_USER\\Software\\Classes\\*\\shell\\HashInat0r", QSettings::NativeFormat);
    return reg.contains("MUIVerb");
#elif defined(Q_OS_LINUX)
    const QString desktopFile = QDir::homePath() + "/.local/share/applications/HashInat0r.desktop";
    return QFileInfo::exists(desktopFile);
#else
    return false;
#endif
}

void HashInat0r::onToggleContextMenu(bool enabled)
{
    const QString appPath = QDir::toNativeSeparators(QCoreApplication::applicationFilePath());

#if defined(Q_OS_WIN)
    const QString baseKey = "HKEY_CURRENT_USER\\Software\\Classes\\*\\shell\\HashInat0r";
    QSettings rootReg(baseKey, QSettings::NativeFormat);

    // Vorherige Einträge komplett bereinigen
    rootReg.remove("");

    if (enabled) {
        rootReg.setValue("MUIVerb", "HashInat0r");
        rootReg.setValue("Icon", appPath);
        rootReg.setValue("SubCommands", "");

        // Eintrag 1 (von max. 16): Öffnen mit HashInat0r
        QSettings openReg(baseKey + "\\shell\\01_Open", QSettings::NativeFormat);
        openReg.setValue("MUIVerb", "Öffnen mit HashInat0r");
        openReg.setValue("Icon", appPath);
        openReg.setValue("CommandFlags", 0x40); // Trennlinie unter diesem Eintrag
        openReg.setValue("command/.", QString("\"%1\" \"%2\"").arg(appPath, "%1"));

        // Maximal 15 Schnell-Hashes (1 + 15 = 16 Einträge Gesamtlimit in Windows)
        const QStringList quickAlgos = {
            "CRC32", "CRC32C", "XXH3-128",
            "MD5",
            "SHA1", "SHA256", "SHA384", "SHA512",
            "SHA3_256", "SHA3_512",
            "BLAKE2B_256", "BLAKE2B_512", "BLAKE2S_256", "BLAKE3",
            "KECCAK_256"
        };

        const QStringList available = ChecksumJob::availableAlgorithms();
        int slot = 2; // Startet bei 02, da 01 "Öffnen mit" ist

        for (const QString &algo : quickAlgos) {
            if (!available.contains(algo) || slot > 16) {
                continue;
            }

            QString safeKey = algo;
            safeKey.remove('-');

            const QString itemPath = QString("%1\\shell\\%2_%3")
                                         .arg(baseKey)
                                         .arg(slot++, 2, 10, QLatin1Char('0'))
                                         .arg(safeKey);

            QSettings itemReg(itemPath, QSettings::NativeFormat);
            itemReg.setValue("MUIVerb", algo);
            itemReg.setValue("command/.",
                             QString("\"%1\" \"%2\" \"%3\"").arg(appPath, "%1", algo));
        }

        ui->statusbar->showMessage("HashInat0r Schnellmenü erfolgreich registriert!", 3500);
    } else {
        ui->statusbar->showMessage("Windows-Kontextmenü entfernt.", 3500);
    }

#elif defined(Q_OS_LINUX)
    const QString appsDir = QDir::homePath() + "/.local/share/applications";
    const QString desktopFile = appsDir + "/HashInat0r.desktop";
    // Zusätzlich für Nautilus/Nemo/Caja File-Manager Scripts:
    const QString nautilusScript = QDir::homePath() + "/.local/share/nautilus/scripts/Mit HashInat0r prüfen";

    if (enabled) {
        QDir().mkpath(appsDir);
        QFile file(desktopFile);
        if (file.open(QIODevice::WriteOnly | QIODevice::Text)) {
            QTextStream out(&file);
            out << "[Desktop Entry]\n"
                << "Type=Application\n"
                << "Name=HashInat0r\n"
                << "Comment=Checksummen und Hashes berechnen\n"
                << "Exec=\"" << appPath << "\" %f\n"
                << "Terminal=false\n"
                << "Categories=Utility;\n";
            file.close();
        }
        ui->statusbar->showMessage("Linux .desktop-Eintrag erstellt ('Öffnen mit' verfügbar).", 4000);
    } else {
        QFile::remove(desktopFile);
        QFile::remove(nautilusScript);
        ui->statusbar->showMessage("Linux-Integration entfernt.", 3500);
    }

#elif defined(Q_OS_MACOS)
    QMessageBox::information(this, "macOS Hinweis",
                             "Unter macOS kannst du das Kontextmenü über die Kurzbefehle-App (Quick Action) "
                             "oder per 'Öffnen mit -> Immer öffnen mit' für die HashInat0r.app einrichten.");
#endif
}
