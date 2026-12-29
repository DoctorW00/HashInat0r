#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <QHash>
#include <QCryptographicHash>

#include <optional>

class ChecksumWorker final : public QObject
{
    Q_OBJECT

public:
    ChecksumWorker(QString filePath, QStringList algorithms);

    // Liefert die Algorithmen, die Qt in diesem Build unterstützt,
    // sowie BLAKE3.
    static QStringList availableAlgorithms();

public slots:
    void run();

signals:
    void progress(const QString &filePath, qint64 bytesRead, qint64 totalBytes);
    void finished(const QString &filePath,
                  const QHash<QString, QString> &checksums);
    void error(const QString &filePath, const QString &message);
    void done();

private:
    static std::optional<QCryptographicHash::Algorithm>
    qtAlgorithm(const QString &name);

    QString m_filePath;
    QStringList m_algorithms;
};
