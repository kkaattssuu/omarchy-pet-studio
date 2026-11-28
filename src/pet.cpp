#include "pet.h"

#include <QBuffer>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QImageReader>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QUuid>
#include <archive.h>
#include <archive_entry.h>
#include <memory>
#include <stdexcept>

namespace {
constexpr int manifestLimit = 64 * 1024;
constexpr int sheetLimit = 20 * 1024 * 1024;

void require(bool condition, const char *message)
{
    if (!condition)
        throw std::runtime_error(QCoreApplication::translate("Pet", message).toStdString());
}

QByteArray readFile(const QString &path, int limit)
{
    QFile file(path);
    const QFileInfo info(file);
    require(info.isFile() && !info.isSymLink() && file.open(QIODevice::ReadOnly),
            QT_TRANSLATE_NOOP("Pet", "Could not open a regular bundle file."));
    const auto bytes = file.read(limit + 1);
    require(!bytes.isEmpty() && bytes.size() <= limit,
            QT_TRANSLATE_NOOP("Pet", "A bundle file is empty or exceeds its size limit."));
    return bytes;
}

QHash<QString, QByteArray> readZip(const QString &path)
{
    std::unique_ptr<archive, decltype(&archive_read_free)> zip(archive_read_new(), archive_read_free);
    archive_read_support_format_zip(zip.get());
    require(archive_read_open_filename(zip.get(), QFile::encodeName(path).constData(), 16384) == ARCHIVE_OK,
            QT_TRANSLATE_NOOP("Pet", "Could not open the ZIP bundle."));
    QHash<QString, QByteArray> files;
    archive_entry *entry;
    int status;
    int count = 0;
    qsizetype total = 0;
    while ((status = archive_read_next_header(zip.get(), &entry)) == ARCHIVE_OK) {
        require(++count <= 256, QT_TRANSLATE_NOOP("Pet", "The ZIP bundle contains too many entries."));
        if (archive_entry_filetype(entry) != AE_IFREG || archive_entry_hardlink(entry))
            continue;
        const auto name = QString::fromUtf8(archive_entry_pathname(entry));
        const auto filename = QFileInfo(name).fileName();
        const auto suffix = QFileInfo(name).suffix().toLower();
        if (filename != "pet.json" && suffix != "png" && suffix != "webp")
            continue;
        const int limit = filename == "pet.json" ? manifestLimit : sheetLimit;
        QByteArray bytes;
        char buffer[16384];
        la_ssize_t read;
        while ((read = archive_read_data(zip.get(), buffer, sizeof(buffer))) > 0) {
            total += read;
            require(bytes.size() + read <= limit && total <= sheetLimit + manifestLimit,
                    QT_TRANSLATE_NOOP("Pet", "The ZIP bundle exceeds its size limit."));
            bytes.append(buffer, read);
        }
        require(read == 0 && !files.contains(name),
                QT_TRANSLATE_NOOP("Pet", "The ZIP bundle is corrupt or contains duplicate files."));
        files.insert(name, bytes);
    }
    require(status == ARCHIVE_EOF, QT_TRANSLATE_NOOP("Pet", "The ZIP bundle is corrupt."));
    return files;
}

QVector<Animation> defaults()
{
    const auto timed = [](int frames, int duration, int hold) {
        QVector<int> times(frames, duration);
        times.last() = hold;
        return times;
    };
    return {
        {"idle", 0, {1680, 660, 660, 840, 840, 1920}},
        {"running-right", 1, timed(8, 120, 220)},
        {"running-left", 2, timed(8, 120, 220)},
        {"waving", 3, timed(4, 140, 280)},
        {"jumping", 4, timed(5, 140, 280)},
        {"failed", 5, timed(8, 140, 240)},
        {"waiting", 6, timed(6, 150, 260)},
        {"running", 7, timed(6, 120, 220)},
        {"review", 8, timed(6, 150, 280)}
    };
}
}

Pet Pet::load(const QString &path)
{
    const QFileInfo source(path);
    QDir folder(source.isDir() ? source.absoluteFilePath() : source.absolutePath());
    const auto extension = source.suffix().toLower();
    const bool raw = !source.isDir() && (extension == "png" || extension == "webp");
    const bool zipped = !source.isDir() && !raw && source.fileName() != "pet.json";
    QHash<QString, QByteArray> files;
    QString prefix;
    QByteArray json;
    if (zipped) {
        files = readZip(path);
        QStringList manifests;
        for (const auto &name : files.keys())
            if (QFileInfo(name).fileName() == "pet.json")
                manifests.append(name);
        require(manifests.size() == 1, QT_TRANSLATE_NOOP("Pet", "The ZIP must contain one pet.json."));
        json = files.value(manifests.first());
        prefix = manifests.first().left(manifests.first().size() - 8);
    } else if (!raw) {
        json = readFile(folder.filePath("pet.json"), manifestLimit);
    }

    Pet pet;
    if (!raw) {
        const auto document = QJsonDocument::fromJson(json);
        require(document.isObject(), QT_TRANSLATE_NOOP("Pet", "pet.json must contain a JSON object."));
        pet.manifest = document.object();
    }
    pet.name = pet.manifest.value("displayName").toString().trimmed().left(120);
    if (pet.name.isEmpty())
        pet.name = pet.manifest.value("id").toString(raw || zipped ? source.completeBaseName() :
                                                     QFileInfo(folder.absolutePath()).fileName()).left(120);

    QString image = pet.manifest.value("spritesheetPath").toString();
    if (image.isEmpty()) {
        const bool webp = zipped ? files.contains(prefix + "spritesheet.webp") : folder.exists("spritesheet.webp");
        image = webp ? "spritesheet.webp" : "spritesheet.png";
    }
    // Match Orca's containment rule without extracting archive paths.
    require(!QDir::isAbsolutePath(image) && !image.contains('\\') && !image.contains(QChar::Null)
                && !image.split('/').contains(".."),
            QT_TRANSLATE_NOOP("Pet", "The spritesheet path must stay inside the bundle."));
    if (!raw && !zipped) {
        QFileInfo sheet(folder.filePath(image));
        require(sheet.canonicalFilePath().startsWith(QFileInfo(folder.absolutePath()).canonicalFilePath() + '/'),
                QT_TRANSLATE_NOOP("Pet", "The spritesheet is missing or outside the bundle."));
    }
    auto bytes = zipped ? files.value(prefix + image) :
                 readFile(raw ? source.absoluteFilePath() : folder.filePath(image), sheetLimit);
    QBuffer buffer(&bytes);
    buffer.open(QIODevice::ReadOnly);
    QImageReader reader(&buffer);
    reader.setDecideFormatFromContent(true);
    const auto size = reader.size();
    require((reader.format() == "png" || reader.format() == "webp") &&
                (size == QSize(1536, 1872) || size == QSize(1536, 2288)),
            QT_TRANSLATE_NOOP("Pet", "Expected a 1536 × 1872 or 1536 × 2288 PNG or WebP spritesheet."));
    pet.sheet = reader.read();
    require(!pet.sheet.isNull() && pet.sheet.hasAlphaChannel(),
            QT_TRANSLATE_NOOP("Pet", "Could not decode a spritesheet with transparency."));
    pet.looks = size.height() == 2288;
    pet.animations = defaults();

    const auto frame = pet.manifest.value("frame").toObject();
    require(frame.value("width").toInt(cellWidth) == cellWidth &&
                frame.value("height").toInt(cellHeight) == cellHeight,
            QT_TRANSLATE_NOOP("Pet", "The bundle must use 192 × 208 cells."));
    const double fps = pet.manifest.value("fps").toDouble();
    require(!pet.manifest.contains("fps") || (fps >= 1.0 / 60 && fps <= 60),
            QT_TRANSLATE_NOOP("Pet", "The bundle has an invalid frame rate."));
    if (fps > 0)
        for (auto &animation : pet.animations)
            animation.durations.fill(qRound(1000 / fps));

    const auto custom = pet.manifest.value("animations").toObject();
    if (!custom.isEmpty()) {
        pet.animations.clear();
        for (auto it = custom.begin(); it != custom.end(); ++it) {
            const auto data = it.value().toObject();
            const int row = data.value("row").toInt(-1);
            const int frames = data.value("frames").toInt();
            require(row >= 0 && row < size.height() / cellHeight && frames >= 1 && frames <= 8,
                    QT_TRANSLATE_NOOP("Pet", "A custom animation is outside the spritesheet."));
            QVector<int> durations(frames, fps > 0 ? qRound(1000 / fps) : 125);
            const auto holds = data.value("frameDurationsMs").toArray();
            if (data.contains("frameDurationsMs")) {
                require(holds.size() == frames, QT_TRANSLATE_NOOP("Pet", "Frame durations must match the frame count."));
                for (int i = 0; i < frames; ++i) {
                    durations[i] = holds[i].toInt();
                    require(durations[i] >= 1 && durations[i] <= 60000,
                            QT_TRANSLATE_NOOP("Pet", "A custom frame duration is out of range."));
                }
            }
            pet.animations.append({it.key(), row, durations});
        }
    }
    const auto idle = pet.manifest.value("defaultAnimation").toString("idle");
    for (int i = 0; i < pet.animations.size(); ++i)
        if (pet.animations[i].name == idle)
            pet.idle = i;

    const QImage pixels = pet.sheet.convertToFormat(QImage::Format_ARGB32);
    const auto checkCell = [&pixels](int row, int column) {
        bool visible = false;
        bool transparent = false;
        for (int y = row * cellHeight; y < (row + 1) * cellHeight && !(visible && transparent); ++y) {
            const auto *line = reinterpret_cast<const QRgb *>(pixels.constScanLine(y));
            for (int x = column * cellWidth; x < (column + 1) * cellWidth; ++x) {
                visible |= qAlpha(line[x]) > 0;
                transparent |= qAlpha(line[x]) == 0;
            }
        }
        require(visible && transparent, QT_TRANSLATE_NOOP("Pet", "A required frame is blank or has no transparent background."));
    };
    for (const auto &animation : pet.animations)
        for (int column = 0; column < animation.durations.size(); ++column)
            checkCell(animation.row, column);
    if (pet.looks)
        for (int row = 9; row <= 10; ++row)
            for (int column = 0; column < 8; ++column)
                checkCell(row, column);
    return pet;
}

QString Pet::library()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/pets";
}

QString Pet::remove(const QString &path)
{
    const QFileInfo target(path);
    require(target.isDir() && !target.isSymLink()
                && QDir::cleanPath(target.absolutePath()) == QDir::cleanPath(library()),
            QT_TRANSLATE_NOOP("Pet", "Only pets in your local library can be deleted."));
    QString name = target.fileName();
    QFile manifest(QDir(target.absoluteFilePath()).filePath("pet.json"));
    if (manifest.open(QIODevice::ReadOnly))
        name = QJsonDocument::fromJson(manifest.read(manifestLimit))
                   .object().value("displayName").toString(name);
    require(QDir(target.absoluteFilePath()).removeRecursively(),
            QT_TRANSLATE_NOOP("Pet", "Could not delete the pet."));
    return name;
}

QString Pet::install() const
{
    QDir root(library());
    require(QDir().mkpath(root.absolutePath()), QT_TRANSLATE_NOOP("Pet", "Could not create the pet library."));
    QTemporaryDir stage(root.filePath(".import-XXXXXX"));
    require(stage.isValid(), QT_TRANSLATE_NOOP("Pet", "Could not stage the imported pet."));
    QByteArray imageBytes;
    QBuffer buffer(&imageBytes);
    buffer.open(QIODevice::WriteOnly);
    require(sheet.save(&buffer, "PNG") && imageBytes.size() <= sheetLimit,
            QT_TRANSLATE_NOOP("Pet", "Could not encode the pet for local storage."));
    QSaveFile sprite(stage.filePath("spritesheet.png"));
    require(sprite.open(QIODevice::WriteOnly) && sprite.write(imageBytes) == imageBytes.size() && sprite.commit(),
            QT_TRANSLATE_NOOP("Pet", "Could not save the spritesheet."));
    auto metadata = manifest;
    metadata["displayName"] = name;
    metadata["spritesheetPath"] = "spritesheet.png";
    auto json = QJsonDocument(metadata).toJson(QJsonDocument::Compact);
    QSaveFile file(stage.filePath("pet.json"));
    require(file.open(QIODevice::WriteOnly) && file.write(json) == json.size() && file.commit(),
            QT_TRANSLATE_NOOP("Pet", "Could not save the pet manifest."));
    const auto destination = root.filePath(QUuid::createUuid().toString(QUuid::WithoutBraces));
    require(root.rename(stage.path(), destination), QT_TRANSLATE_NOOP("Pet", "Could not publish the pet."));
    stage.setAutoRemove(false);
    return destination;
}
