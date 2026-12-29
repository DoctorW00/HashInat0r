#include "checksumjob.h"
#include "checksumworker.h"

ChecksumJob::ChecksumJob(QObject *parent)
    : QObject(parent)
{}

ChecksumJob::~ChecksumJob()
{
    if (m_thread && m_thread->isRunning()) {
        m_thread->requestInterruption();
        m_thread->quit();
        m_thread->wait();
    }
}

void ChecksumJob::cancel()
{
    if (m_thread && m_thread->isRunning()) {
        m_thread->requestInterruption();
    }
}

QStringList ChecksumJob::availableAlgorithms()
{
    return ChecksumWorker::availableAlgorithms();
}

void ChecksumJob::start(const QString &filePath,
                        const QStringList &algorithms)
{
    if (m_thread && m_thread->isRunning()) {
        emit error(filePath,
                   QStringLiteral("Dieser ChecksumJob läuft bereits."));
        return;
    }

    auto *thread = new QThread(this);
    auto *worker = new ChecksumWorker(filePath, algorithms);

    worker->moveToThread(thread);
    m_thread = thread;

    connect(thread, &QThread::started,
            worker, &ChecksumWorker::run);

    connect(worker, &ChecksumWorker::progress,
            this, &ChecksumJob::progress);

    connect(worker, &ChecksumWorker::finished,
            this, &ChecksumJob::finished);

    connect(worker, &ChecksumWorker::error,
            this, &ChecksumJob::error);

    connect(worker, &ChecksumWorker::done,
            thread, &QThread::quit);

    connect(thread, &QThread::finished,
            worker, &QObject::deleteLater);

    connect(thread, &QThread::finished,
            thread, &QObject::deleteLater);

    connect(thread, &QThread::finished, this,
            [this, thread] {
                if (m_thread == thread)
                    m_thread = nullptr;
            });

    thread->start();
}
