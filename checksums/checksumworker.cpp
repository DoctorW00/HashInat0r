#include "checksumworker.h"

#include <QByteArray>
#include <QFile>
#include <QFileDevice>
#include <QFileInfo>
#include <QMetaEnum>
#include <QString>

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <utility>
#include <vector>
#include <QThread>

#include "blake3/blake3.h"

#define XXH_STATIC_LINKING_ONLY
#include "xxhash/xxhash.h"

namespace {

std::array<std::uint32_t, 256> makeCrcTable(std::uint32_t polynomial)
{
    std::array<std::uint32_t, 256> table{};

    for (std::uint32_t i = 0; i < 256; ++i) {
        std::uint32_t value = i;

        for (int bit = 0; bit < 8; ++bit) {
            value = (value & 1u)
            ? (value >> 1) ^ polynomial
            : value >> 1;
        }

        table[i] = value;
    }

    return table;
}

void updateCrc(
    std::uint32_t &crc,
    const QByteArray &data,
    const std::array<std::uint32_t, 256> &table)
{
    for (unsigned char byte : data) {
        const auto index =
            static_cast<std::uint8_t>((crc ^ byte) & 0xFFu);

        crc = table[index] ^ (crc >> 8);
    }
}

} // namespace

ChecksumWorker::ChecksumWorker(QString filePath, QStringList algorithms)
    : m_filePath(std::move(filePath)),
    m_algorithms(std::move(algorithms))
{}

QStringList ChecksumWorker::availableAlgorithms()
{
    QStringList result;

    const QMetaEnum meta =
        QMetaEnum::fromType<QCryptographicHash::Algorithm>();

    for (int i = 0; i < meta.keyCount(); ++i) {
        const QString name = QString::fromLatin1(meta.key(i));

        // NumAlgorithms ist der Enum-Sentinel, kein Hashalgorithmus.
        if (name == QStringLiteral("NumAlgorithms"))
            continue;

        const auto algorithm =
            static_cast<QCryptographicHash::Algorithm>(meta.value(i));

        if (QCryptographicHash::supportsAlgorithm(algorithm))
            result << name.toUpper();
    }

    result << QStringLiteral("BLAKE3");
    result << QStringLiteral("CRC32");
    result << QStringLiteral("CRC32C");
    result << QStringLiteral("XXH3-128");

    result.removeDuplicates();
    result.sort(Qt::CaseInsensitive);

    return result;
}

std::optional<QCryptographicHash::Algorithm>
ChecksumWorker::qtAlgorithm(const QString &name)
{
    const QMetaEnum meta =
        QMetaEnum::fromType<QCryptographicHash::Algorithm>();

    for (int i = 0; i < meta.keyCount(); ++i) {
        if (QString::fromLatin1(meta.key(i))
                .compare(name, Qt::CaseInsensitive) != 0) {
            continue;
        }

        const auto algorithm =
            static_cast<QCryptographicHash::Algorithm>(meta.value(i));

        if (QCryptographicHash::supportsAlgorithm(algorithm))
            return algorithm;
    }

    return std::nullopt;
}

void ChecksumWorker::run()
{
    QFile file(m_filePath);

    if (!file.open(QIODevice::ReadOnly)) {
        emit error(m_filePath, file.errorString());
        emit done();
        return;
    }

    const qint64 totalBytes = QFileInfo(m_filePath).size();

    QStringList requested = m_algorithms;
    if (requested.isEmpty())
        requested = availableAlgorithms();

    using HashEntry =
        std::pair<QString, std::unique_ptr<QCryptographicHash>>;

    std::vector<HashEntry> hashes;

    bool useBlake3 = false;
    bool useCrc32 = false;
    bool useCrc32C = false;
    bool useXXH3_128 = false;

    std::uint32_t crc32 = 0xFFFFFFFFu;
    std::uint32_t crc32c = 0xFFFFFFFFu;

    static const auto crc32Table =
        makeCrcTable(0xEDB88320u); // CRC-32/ISO-HDLC

    static const auto crc32cTable =
        makeCrcTable(0x82F63B78u); // CRC-32C/Castagnoli

    std::unique_ptr<XXH3_state_t, decltype(&XXH3_freeState)> xxh3State(
        nullptr,
        &XXH3_freeState);

    for (const QString &requestedName : requested) {
        const QString name = requestedName.trimmed().toUpper();

        if (name == QStringLiteral("BLAKE3")) {
            useBlake3 = true;
            continue;
        }

        if (name == QStringLiteral("CRC32")) {
            useCrc32 = true;
            continue;
        }

        if (name == QStringLiteral("CRC32C")) {
            useCrc32C = true;
            continue;
        }

        if (name == QStringLiteral("XXH3-128")) {
            useXXH3_128 = true;
            continue;
        }

        const auto algorithm = qtAlgorithm(name);
        if (!algorithm.has_value()) {
            emit error(
                m_filePath,
                QStringLiteral("Unbekannter oder nicht verfügbarer Algorithmus: %1")
                    .arg(requestedName));
            emit done();
            return;
        }

        hashes.emplace_back(
            name,
            std::make_unique<QCryptographicHash>(*algorithm));
    }

    blake3_hasher blake3Hasher;
    if (useBlake3)
        blake3_hasher_init(&blake3Hasher);

    if (useXXH3_128) {
        xxh3State.reset(XXH3_createState());

        if (!xxh3State ||
            XXH3_128bits_reset(xxh3State.get()) != XXH_OK) {
            emit error(
                m_filePath,
                QStringLiteral("XXH3-128 konnte nicht initialisiert werden."));
            emit done();
            return;
        }
    }

    constexpr qint64 chunkSize = 1024 * 1024;
    qint64 bytesRead = 0;

    while (!file.atEnd()) {
        if (QThread::currentThread()->isInterruptionRequested()) {
            emit error(m_filePath, QStringLiteral("Berechnung abgebrochen."));
            emit done();
            return;
        }

        const QByteArray chunk = file.read(chunkSize);

        if (chunk.isEmpty()) {
            if (file.error() != QFileDevice::NoError) {
                emit error(m_filePath, file.errorString());
                emit done();
                return;
            }

            break;
        }

        for (auto &entry : hashes)
            entry.second->addData(chunk);

        if (useBlake3) {
            blake3_hasher_update(
                &blake3Hasher,
                chunk.constData(),
                static_cast<size_t>(chunk.size()));
        }

        if (useCrc32)
            updateCrc(crc32, chunk, crc32Table);

        if (useCrc32C)
            updateCrc(crc32c, chunk, crc32cTable);

        if (useXXH3_128 &&
            XXH3_128bits_update(
                xxh3State.get(),
                chunk.constData(),
                static_cast<size_t>(chunk.size())) != XXH_OK) {
            emit error(
                m_filePath,
                QStringLiteral("Fehler bei der XXH3-128-Berechnung."));
            emit done();
            return;
        }

        bytesRead += chunk.size();
        emit progress(m_filePath, bytesRead, totalBytes);
    }

    QHash<QString, QString> checksums;

    for (auto &entry : hashes) {
        checksums.insert(
            entry.first,
            QString::fromLatin1(entry.second->result().toHex()));
    }

    if (useBlake3) {
        unsigned char digest[BLAKE3_OUT_LEN];

        blake3_hasher_finalize(
            &blake3Hasher,
            digest,
            sizeof(digest));

        const QByteArray digestBytes(
            reinterpret_cast<const char *>(digest),
            BLAKE3_OUT_LEN);

        checksums.insert(
            QStringLiteral("BLAKE3"),
            QString::fromLatin1(digestBytes.toHex()));
    }

    if (useCrc32) {
        const std::uint32_t finalCrc32 = crc32 ^ 0xFFFFFFFFu;

        checksums.insert(
            QStringLiteral("CRC32"),
            QStringLiteral("%1")
                .arg(finalCrc32, 8, 16, QLatin1Char('0'))
                .toUpper());
    }

    if (useCrc32C) {
        const std::uint32_t finalCrc32c = crc32c ^ 0xFFFFFFFFu;

        checksums.insert(
            QStringLiteral("CRC32C"),
            QStringLiteral("%1")
                .arg(finalCrc32c, 8, 16, QLatin1Char('0'))
                .toUpper());
    }

    if (useXXH3_128) {
        const XXH128_hash_t hash =
            XXH3_128bits_digest(xxh3State.get());

        const QString hexHash =
            QStringLiteral("%1%2")
                .arg(static_cast<qulonglong>(hash.high64),
                     16, 16, QLatin1Char('0'))
                .arg(static_cast<qulonglong>(hash.low64),
                     16, 16, QLatin1Char('0'))
                .toUpper();

        checksums.insert(QStringLiteral("XXH3-128"), hexHash);
    }

    emit finished(m_filePath, checksums);
    emit done();
}
