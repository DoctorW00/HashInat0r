#pragma once

#include <QObject>
#include <QHash>
#include <QPointer>
#include <QString>
#include <QStringList>
#include <QThread>

class ChecksumWorker;

class ChecksumJob final : public QObject
{
    Q_OBJECT

public:
    explicit ChecksumJob(QObject *parent = nullptr);
    ~ChecksumJob() override;

    void start(const QString &filePath, const QStringList &algorithms = {});
    void cancel();
    static QStringList availableAlgorithms();

signals:
    void progress(const QString &filePath,
                  qint64 bytesRead,
                  qint64 totalBytes);

    void finished(const QString &filePath,
                  const QHash<QString, QString> &checksums);

    void error(const QString &filePath, const QString &message);

private:
    QPointer<QThread> m_thread;
};
