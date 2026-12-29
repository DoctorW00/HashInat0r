#ifndef HASHINAT0R_H
#define HASHINAT0R_H

#include <QMainWindow>
#include <QHash>
#include <QLineEdit>
#include <QCheckBox>
#include <QGroupBox>
#include "checksums/checksumjob.h"

QT_BEGIN_NAMESPACE
namespace Ui { class HashInat0r; }
QT_END_NAMESPACE

class HashInat0r : public QMainWindow
{
    Q_OBJECT

public:
    HashInat0r(QWidget *parent = nullptr);
    ~HashInat0r();

    void openFileFromExternal(const QString &filePath, const QString &singleAlgorithm = QString());

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dropEvent(QDropEvent *event) override;

private slots:
    void onOpenFileClicked();
    void onStartStopClicked();
    void onCopyAllClicked();
    void onToggleContextMenu(bool enabled);

private:
    struct HashRow {
        QLineEdit *lineEdit = nullptr;
        QCheckBox *checkBox = nullptr;
    };

    void setupDynamicHashGroups();
    void selectFile(const QString &filePath);
    void setRunningState(bool running);
    void updateStartStopButtonState();
    void applyTheme();
    QString determineGroupName(const QString &algorithm) const;

    Ui::HashInat0r *ui;
    ChecksumJob *m_job;
    bool m_isRunning = false;
    QHash<QString, HashRow> m_hashRows;
    QHash<QGroupBox*, QList<QCheckBox*>> m_groupCheckBoxes;

    void setupMenuBar();
    bool isContextMenuRegistered() const;
};

#endif // HASHINAT0R_H
