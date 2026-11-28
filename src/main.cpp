#include "agents.h"
#include "filepicker.h"
#include "pet.h"

#include <LayerShellQt/Window>
#include <QCursor>
#include <QHoverEvent>
#include <QIcon>
#include <QImageIOHandler>
#include <QImageReader>
#include <QStyleHints>
#include <QMouseEvent>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QJsonArray>
#include <QLocalServer>
#include <QLocalSocket>
#include <QLockFile>
#include <QPainter>
#include <QProcess>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickPaintedItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QSet>
#include <QSettings>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTimer>
#include <cstdio>
#include <signal.h>
#include <unistd.h>
#include <memory>
#include <cmath>
#include <algorithm>
#include <QScreen>

class Sprite : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(QString bundle READ bundle WRITE setBundle NOTIFY bundleChanged)
    Q_PROPERTY(QString animation READ animation WRITE setAnimation NOTIFY animationChanged)
    Q_PROPERTY(bool reducedMotion READ reducedMotion WRITE setReducedMotion NOTIFY reducedMotionChanged)
public:
    explicit Sprite(QQuickItem *parent = nullptr) : QQuickPaintedItem(parent)
    {
        timer.setSingleShot(true);
        connect(&timer, &QTimer::timeout, this, [this] {
            if (oneShot && column + 1 == pet.animations[index].durations.size()) {
                setAnimation(restingAnimation);
                return;
            }
            column = (column + 1) % pet.animations[index].durations.size();
            update();
            timer.start(pet.animations[index].durations[column]);
        });
    }

    QString bundle() const { return path; }
    QString animation() const { return state; }
    void setBundle(const QString &value)
    {
        if (path == value)
            return;
        path = value;
        timer.stop();
        pet = {};
        try {
            if (!path.isEmpty())
                pet = Pet::load(path);
        } catch (const std::exception &error) {
            qWarning("%s", error.what());
        }
        setAnimation(state);
        emit bundleChanged();
    }

    void setAnimation(const QString &value)
    {
        state = value;
        looking = false;
        oneShot = false;
        column = 0;
        timer.stop();
        if (!pet.sheet.isNull()) {
            index = pet.idle;
            for (int i = 0; i < pet.animations.size(); ++i)
                if (pet.animations[i].name == value)
                    index = i;
            if (!still)
                timer.start(pet.animations[index].durations.first());
        }
        update();
        emit animationChanged();
    }

    void setRestingAnimation(const QString &value, bool interrupt = false)
    {
        restingAnimation = value;
        if (dragging) {
            stateBeforeDrag = value;
            return;
        }
        if ((interrupt || !oneShot) && state != value)
            setAnimation(value);
    }

    void react(const QString &value)
    {
        if (still || dragging || pet.sheet.isNull())
            return;
        const bool exists = std::any_of(pet.animations.cbegin(), pet.animations.cend(),
                                        [&value](const Animation &animation) { return animation.name == value; });
        if (exists) {
            setAnimation(value);
            oneShot = true;
        }
    }

    bool reducedMotion() const { return still; }

    void setReducedMotion(bool value)
    {
        if (still == value)
            return;
        still = value;
        setAnimation(oneShot ? restingAnimation : state);
        emit reducedMotionChanged();
    }

    void wave()
    {
        react("waving");
    }

    void hoverMoveEvent(QHoverEvent *event) override
    {
        if (still || dragging || !pet.looks || oneShot || !state.isEmpty())
            return;
        const QPointF delta = event->position() - boundingRect().center();
        if (qAbs(delta.x()) + qAbs(delta.y()) < 12) {
            if (looking)
                setAnimation({});
            return;
        }
        constexpr double sector = 0.392699081698724;
        direction = (qRound(std::atan2(delta.x(), -delta.y()) / sector) + 16) % 16;
        looking = true;
        timer.stop();
        update();
    }

    void hoverLeaveEvent(QHoverEvent *) override
    {
        if (looking)
            setAnimation({});
    }

    void mousePressEvent(QMouseEvent *event) override
    {
        if (event->button() == Qt::LeftButton) {
            pressPosition = event->position();
            setKeepMouseGrab(true);
        } else if (event->button() == Qt::RightButton) {
            emit hideRequested();
        }
    }

    void mouseMoveEvent(QMouseEvent *event) override
    {
        if (!(event->buttons() & Qt::LeftButton))
            return;
        const QPointF delta = event->position() - pressPosition;
        if (!dragging && delta.manhattanLength() < QGuiApplication::styleHints()->startDragDistance())
            return;
        if (!dragging)
            stateBeforeDrag = oneShot ? restingAnimation : state;
        dragging = true;
        emit dragMoved(pressPosition, event->position());
    }

    void mouseReleaseEvent(QMouseEvent *event) override
    {
        if (event->button() != Qt::LeftButton)
            return;
        const bool wasDragging = dragging;
        mouseUngrabEvent();
        if (!wasDragging)
            wave();
    }

    void mouseUngrabEvent() override
    {
        setKeepMouseGrab(false);
        if (dragging) {
            dragging = false;
            setAnimation(stateBeforeDrag);
            emit dragFinished();
        }
    }

    void paint(QPainter *painter) override
    {
        if (pet.sheet.isNull())
            return;
        QSizeF size(Pet::cellWidth, Pet::cellHeight);
        size.scale(boundingRect().size(), Qt::KeepAspectRatio);
        QRectF target(QPointF(), size);
        target.moveCenter(boundingRect().center());
        const int row = looking ? 9 + direction / 8 : pet.animations[index].row;
        const int frame = looking ? direction % 8 : column;
        painter->drawImage(target, pet.sheet,
                           QRect(frame * Pet::cellWidth, row * Pet::cellHeight,
                                 Pet::cellWidth, Pet::cellHeight));
    }

signals:
    void bundleChanged();
    void animationChanged();
    void reducedMotionChanged();
    void hideRequested();
    void dragMoved(QPointF grabOffset, QPointF pointerPosition);
    void dragFinished();

private:
    Pet pet;
    QString path;
    QString state;
    QString restingAnimation;
    QTimer timer;
    int index = 0;
    int column = 0;
    int direction = 0;
    bool looking = false;
    bool oneShot = false;
    bool still = false;
    bool dragging = false;
    QPointF pressPosition;
    QString stateBeforeDrag;
};

class AgentActivity {
public:
    explicit AgentActivity(Sprite &sprite) : sprite(sprite)
    {
        clock.start();
        expiry.setInterval(60000);
        QObject::connect(&expiry, &QTimer::timeout, &sprite, [this] {
            if (prune())
                update();
        });
        expiry.start();
    }

    void accept(const QString &session, const QString &event, const QString &turn)
    {
        if (session.isEmpty() || session.size() > 256 || turn.size() > 256)
            return;

        const bool expired = prune();
        const auto existing = sessions.constFind(session);
        const bool known = existing != sessions.constEnd();
        // Clear events for an older turn must not overwrite the current turn.
        if (known && event != "working" && !turn.isEmpty() && !existing->turn.isEmpty() && turn != existing->turn) {
            if (expired)
                update();
            return;
        }

        if (event == "working" || event == "waiting" || event == "review" ||
            (event == "resume" && known)) {
            if (sessions.size() < 256 || known) {
                const auto activeTurn = turn.isEmpty() && known ? existing->turn : turn;
                sessions.insert(session, {event == "resume" ? QStringLiteral("working") : event,
                                          activeTurn, clock.elapsed()});
                update();
            }
        } else if (event == "complete" || event == "failed" || event == "clear") {
            const bool removed = sessions.remove(session) > 0;
            if (removed || expired)
                update();
            if (removed && current != "waiting" && event != "clear")
                sprite.react(event == "complete" ? QStringLiteral("jumping") : QStringLiteral("failed"));
        } else if (expired) {
            update();
        }
    }

    QString state() const { return current.isEmpty() ? QStringLiteral("idle") : current; }

private:
    struct Session {
        QString activity;
        QString turn;
        qint64 updated;
    };

    bool prune()
    {
        const auto cutoff = clock.elapsed() - 60 * 60 * 1000;
        const auto size = sessions.size();
        sessions.removeIf([cutoff](const auto &entry) { return entry.value().updated < cutoff; });
        return size != sessions.size();
    }

    void update()
    {
        QString next;
        for (const auto &session : std::as_const(sessions)) {
            if (session.activity == "waiting") {
                next = "waiting";
                break;
            }
            if (session.activity == "review")
                next = "review";
            else if (next.isEmpty())
                next = "running";
        }
        current = next;
        sprite.setRestingAnimation(current, current == "waiting");
    }

    Sprite &sprite;
    QHash<QString, Session> sessions;
    QString current;
    QElapsedTimer clock;
    QTimer expiry;
};

static QString endpoint()
{
    const auto runtime = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
    return QDir(runtime).filePath("omarchy-pet-studio.sock");
}

static bool messageOverlay(const QByteArray &message)
{
    QLocalSocket socket;
    socket.connectToServer(endpoint());
    if (!socket.waitForConnected(150))
        return false;
    const auto line = message + '\n';
    if (socket.write(line) != line.size())
        return false;
    return socket.bytesToWrite() == 0 || socket.waitForBytesWritten(300);
}

static QJsonObject readActivity()
{
    QLocalSocket socket;
    socket.connectToServer(endpoint());
    if (!socket.waitForConnected(150))
        return {};
    socket.write("{\"queryActivity\":true}\n");
    if (socket.bytesToWrite() && !socket.waitForBytesWritten(300))
        return {};
    if (!socket.canReadLine() && !socket.waitForReadyRead(300))
        return {};
    return QJsonDocument::fromJson(socket.readLine()).object();
}

static void sendActivity(const QString &session, const QString &event, const QString &turn = {})
{
    messageOverlay(QJsonDocument(QJsonObject{{"session", session}, {"activity", event}, {"turn", turn}})
                       .toJson(QJsonDocument::Compact));
}

static void codexHook()
{
    QFile input;
    if (!input.open(stdin, QIODevice::ReadOnly))
        return;
    const auto payload = QJsonDocument::fromJson(input.read(16 * 1024 * 1024)).object();
    const auto session = payload.value("session_id").toString();
    if (session.isEmpty())
        return;
    const auto hook = payload.value("hook_event_name").toString();
    const auto turn = payload.value("turn_id").toString();
    static const QHash<QString, QString> states{
        {"UserPromptSubmit", "working"}, {"PermissionRequest", "waiting"},
        {"PostToolUse", "resume"}, {"Interrupt", "clear"}, {"SessionEnd", "clear"}
    };
    if (hook == "Stop") {
        sendActivity("codex:" + session, payload.value("last_assistant_message").toString().isEmpty()
                                              ? QStringLiteral("clear") : QStringLiteral("complete"), turn);
    } else if (states.contains(hook)) {
        sendActivity("codex:" + session, states.value(hook), turn);
    }
}

static QByteArray overlayMessage(const QString &path)
{
    return QJsonDocument(QJsonObject{{"bundle", QFileInfo(path).absoluteFilePath()}})
        .toJson(QJsonDocument::Compact);
}

struct OverlayPreferences {
    int width = 144;
    int corner = 3;
    bool reducedMotion = false;
    QPointF position{-1, -1};

    static OverlayPreferences read(const QSettings &settings)
    {
        return {qBound(72, settings.value("overlay/width", 144).toInt(), 240),
                qBound(0, settings.value("overlay/corner", 3).toInt(), 3),
                settings.value("overlay/reducedMotion", false).toBool(),
                settings.value("overlay/position", QPointF(-1, -1)).toPointF()};
    }

    void save(QSettings &settings) const
    {
        settings.setValue("overlay/width", width);
        settings.setValue("overlay/corner", corner);
        settings.setValue("overlay/reducedMotion", reducedMotion);
        settings.sync();
    }
};

static bool showOverlay(const QString &path)
{
    if (path.isEmpty())
        throw std::runtime_error(QCoreApplication::translate("Studio", "Select or import a pet first.").toStdString());
    Pet::load(path);
    if (messageOverlay(overlayMessage(path)))
        return true;
    QProcess process;
    process.setProgram(QCoreApplication::applicationFilePath());
    process.setArguments({"overlay", path});
    auto environment = QProcessEnvironment::systemEnvironment();
    // The CLI itself runs headlessly. Its overlay needs the desktop platform.
    if (environment.value("QT_QPA_PLATFORM") == "offscreen")
        environment.remove("QT_QPA_PLATFORM");
    process.setProcessEnvironment(environment);
    return process.startDetached();
}

static QString expandHomePath(QString path)
{
    path = path.trimmed();
    if (path.startsWith("~/"))
        path.replace(0, 1, QDir::homePath());
    return path;
}

static QString removePetBundle(const QString &input)
{
    const auto path = expandHomePath(input);
    const auto name = Pet::remove(path);
    QSettings settings;
    const auto active = settings.value("active").toString();
    if (!active.isEmpty() && QDir::cleanPath(active) == QDir::cleanPath(path)) {
        settings.remove("active");
        settings.sync();
        messageOverlay("{\"stop\":true}");
    }
    return name;
}

struct DecodedReference {
    QString resolvedPath;
    QByteArray format;
    QImageIOHandler::Transformations transformation = QImageIOHandler::TransformationNone;
    QImage image;
};

static bool loadReferenceImage(const QString &inputPath, DecodedReference *decoded, QString *error)
{
    constexpr qint64 maxReferenceBytes = 20 * 1024 * 1024;
    const auto expanded = expandHomePath(inputPath);
    if (expanded.isEmpty()) {
        if (error)
            *error = QCoreApplication::translate("Studio", "Choose a reference image file.");
        return false;
    }
    const QFileInfo info(expanded);
    if (!info.exists() || !info.isFile()) {
        if (error)
            *error = QCoreApplication::translate("Studio", "Could not open the reference image file.");
        return false;
    }
    if (info.size() <= 0 || info.size() > maxReferenceBytes) {
        if (error)
            *error = QCoreApplication::translate("Studio", "The reference image is empty or exceeds the 20 MB size limit.");
        return false;
    }
    QImageReader reader(info.absoluteFilePath());
    reader.setDecideFormatFromContent(true);
    reader.setAutoTransform(true);
    if (!reader.canRead()) {
        if (error)
            *error = QCoreApplication::translate("Studio", "Choose a valid PNG, JPEG, WebP, or GIF image.");
        return false;
    }
    const QByteArray format = reader.format().toLower();
    const auto transformation = reader.transformation();
    const QImage image = reader.read();
    if (image.isNull() || image.size().isEmpty()) {
        if (error)
            *error = QCoreApplication::translate("Studio", "Choose a valid PNG, JPEG, WebP, or GIF image.");
        return false;
    }
    if (decoded) {
        decoded->resolvedPath = info.absoluteFilePath();
        decoded->format = format;
        decoded->transformation = transformation;
        decoded->image = image;
    }
    return true;
}

static bool validateReferenceImage(const QString &inputPath, QString *resolvedPath, QString *error)
{
    DecodedReference decoded;
    if (!loadReferenceImage(inputPath, &decoded, error))
        return false;
    if (resolvedPath)
        *resolvedPath = decoded.resolvedPath;
    return true;
}

static bool stageReferenceImage(const QString &inputPath, const QDir &workspace,
                                QString *stagedPath, QString *stagedName, QString *error)
{
    DecodedReference decoded;
    if (!loadReferenceImage(inputPath, &decoded, error))
        return false;

    QString extension;
    if (decoded.transformation == QImageIOHandler::TransformationNone) {
        if (decoded.format == "png" || decoded.format == "webp" || decoded.format == "gif")
            extension = QString::fromLatin1(decoded.format);
        else if (decoded.format == "jpeg" || decoded.format == "jpg")
            extension = QStringLiteral("jpg");
    }

    if (!extension.isEmpty()) {
        const QString name = QStringLiteral("reference.") + extension;
        const QString destination = workspace.filePath(name);
        if (!QFile::copy(decoded.resolvedPath, destination)) {
            if (error)
                *error = QCoreApplication::translate("Studio", "Could not copy the reference image into the workspace.");
            return false;
        }
        if (stagedPath)
            *stagedPath = destination;
        if (stagedName)
            *stagedName = name;
        return true;
    }

    const QString name = QStringLiteral("reference.png");
    const QString destination = workspace.filePath(name);
    if (!decoded.image.save(destination, "PNG")) {
        if (error)
            *error = QCoreApplication::translate("Studio", "Could not prepare the reference image for the agent.");
        return false;
    }
    if (stagedPath)
        *stagedPath = destination;
    if (stagedName)
        *stagedName = name;
    return true;
}

class Studio : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList pets READ pets NOTIFY petsChanged)
    Q_PROPERTY(QVariantList agents READ agents NOTIFY agentsChanged)
    Q_PROPERTY(bool loadingModels READ loadingModels NOTIFY loadingModelsChanged)
    Q_PROPERTY(QString active READ active NOTIFY activeChanged)
    Q_PROPERTY(QString status READ status NOTIFY statusChanged)
    Q_PROPERTY(QString accent READ accent NOTIFY accentChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(QVariantMap generation READ generation NOTIFY generationChanged)
    Q_PROPERTY(bool overlayVisible READ overlayVisible NOTIFY overlayVisibleChanged)
    Q_PROPERTY(bool choosingImport READ choosingImport NOTIFY choosingImportChanged)
    Q_PROPERTY(bool choosingReference READ choosingReference NOTIFY choosingReferenceChanged)
    Q_PROPERTY(QString referenceImage READ referenceImage NOTIFY referenceImageChanged)
    Q_PROPERTY(QString referenceImageName READ referenceImageName NOTIFY referenceImageChanged)
    Q_PROPERTY(QUrl referenceImageUrl READ referenceImageUrl NOTIFY referenceImageChanged)
    Q_PROPERTY(QString referenceImageError READ referenceImageError NOTIFY referenceImageErrorChanged)
    Q_PROPERTY(int petWidth READ petWidth NOTIFY preferencesChanged)
    Q_PROPERTY(int petCorner READ petCorner NOTIFY preferencesChanged)
    Q_PROPERTY(bool reducedMotion READ reducedMotion NOTIFY preferencesChanged)
public:
    Studio()
    {
        preferences = OverlayPreferences::read(settings);
        selected = settings.value("active").toString();
        if (!QFileInfo::exists(selected))
            selected.clear();
        refresh();
        connect(&filePicker, &FilePicker::busyChanged, this, &Studio::choosingImportChanged);
        connect(&filePicker, &FilePicker::chosen, this, [this](const QUrl &url) {
            emit importSelectionFinished(tryImportPath(url.toLocalFile()));
        });
        connect(&filePicker, &FilePicker::failed, this, [this](const QString &message) {
            setStatus(message);
            emit importSelectionFinished(false);
        });
        connect(&referencePicker, &FilePicker::busyChanged, this, &Studio::choosingReferenceChanged);
        connect(&referencePicker, &FilePicker::chosen, this, [this](const QUrl &url) {
            setReferenceImage(url.toLocalFile());
        });
        connect(&referencePicker, &FilePicker::failed, this, [this](const QString &message) {
            setReferenceImageError(message);
        });
        generator.setChildProcessModifier([] { setpgid(0, 0); });
        // Codex reads piped stdin before running, even when the brief is passed as an argument.
        generator.setStandardInputFile(QProcess::nullDevice());
        modelLoader.setStandardInputFile(QProcess::nullDevice());
        modelLoader.setProcessChannelMode(QProcess::MergedChannels);
        modelLoaderTimeout.setSingleShot(true);
        modelLoaderTimeout.setInterval(4500);
        connect(&modelLoaderTimeout, &QTimer::timeout, this, [this] {
            if (modelLoader.state() != QProcess::NotRunning)
                modelLoader.kill();
        });
        connect(&modelLoader, &QProcess::finished, this, [this](int code, QProcess::ExitStatus exit) {
            modelLoaderTimeout.stop();
            const auto agentId = loadingModelsForId;
            loadingModelsForId.clear();
            const auto output = QString::fromUtf8(modelLoader.readAll());
            if (!agentId.isEmpty() && code == 0 && exit == QProcess::NormalExit) {
                const auto parsed = parseModelListOutput(agentId, output);
                auto list = discoveredModels.value(agentId);
                for (const auto &model : parsed)
                    if (!list.contains(model))
                        list.append(model);
                discoveredModels.insert(agentId, list);
                loadedModelCommands.insert(agentId);
                emit modelSuggestionsChanged(agentId);
            }
            emit loadingModelsChanged();
        });
        connect(&modelLoader, &QProcess::errorOccurred, this, [this](QProcess::ProcessError) {
            modelLoaderTimeout.stop();
            loadingModelsForId.clear();
            emit loadingModelsChanged();
        });
        themeTimer.setInterval(1500);
        connect(&themeTimer, &QTimer::timeout, this, &Studio::readTheme);
        readTheme();
        themeTimer.start();

        connect(&generationTimer, &QTimer::timeout, this, &Studio::updateGeneration);
        connect(&generator, &QProcess::started, this, [this] {
            if (cancelled)
                stopAgent();
            else
                setGenerationPhase("working");
        });
        connect(&generator, &QProcess::readyReadStandardOutput, this, &Studio::readAgentLog);
        connect(&generator, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
            if (error == QProcess::FailedToStart)
                finishGeneration(cancelled ? "cancelled" : "failed",
                                 cancelled ? tr("Generation cancelled.")
                                           : tr("Could not start the agent. %1").arg(generator.errorString()));
        });
        connect(&generator, &QProcess::finished, this, [this](int code, QProcess::ExitStatus exit) {
            readAgentLog();
            if (cancelled) {
                finishGeneration("cancelled", tr("Generation cancelled."));
            } else if (code == 0 && exit == QProcess::NormalExit) {
                setGenerationPhase("checking");
                QTimer::singleShot(0, this, [this] {
                    try {
                        importPath(work->filePath("pet.json"));
                        finishGeneration("done", notice);
                    } catch (const std::exception &error) {
                        finishGeneration("failed", tr("Agent output failed validation. %1")
                                             .arg(QString::fromUtf8(error.what())));
                    }
                });
            } else {
                finishGeneration("failed", tr("The agent exited with code %1. %2").arg(code).arg(agentLog().right(1200)));
            }
        });
    }

    ~Studio() override
    {
        if (modelLoader.state() != QProcess::NotRunning) {
            modelLoader.disconnect(this);
            modelLoader.kill();
            modelLoader.waitForFinished(500);
        }
        if (generator.state() != QProcess::NotRunning) {
            generator.disconnect(this);
            stopAgent();
            generator.waitForFinished(1000);
        }
    }

    QVariantList pets() const { return entries; }
    QVariantList agents() const { return generationAgentOptions(availableAgents, savedAgentModels()); }
    bool loadingModels() const { return !loadingModelsForId.isEmpty(); }

    Q_INVOKABLE void refreshAgents()
    {
        availableAgents = generationAgents();
        emit agentsChanged();
    }

    Q_INVOKABLE QString agentModel(const QString &agentId) const
    {
        if (agentId.isEmpty())
            return {};
        return sanitizeModelName(settings.value("generation/models/" + agentId).toString());
    }

    Q_INVOKABLE void setAgentModel(const QString &agentId, const QString &model)
    {
        if (agentId.isEmpty())
            return;
        const auto clean = sanitizeModelName(model);
        const auto key = QStringLiteral("generation/models/") + agentId;
        if (clean.isEmpty())
            settings.remove(key);
        else
            settings.setValue(key, clean);
        settings.sync();
        emit agentsChanged();
        emit modelSuggestionsChanged(agentId);
    }

    Q_INVOKABLE QStringList modelSuggestions(const QString &agentId) const
    {
        QStringList result;
        const auto current = agentModel(agentId);
        if (!current.isEmpty())
            result.append(current);
        const auto it = std::find_if(availableAgents.cbegin(), availableAgents.cend(),
                                     [&agentId](const GenerationAgent &item) { return item.id == agentId; });
        if (it != availableAgents.cend()) {
            for (const auto &cached : cachedAgentModels(*it))
                if (!result.contains(cached))
                    result.append(cached);
        }
        for (const auto &model : discoveredModels.value(agentId))
            if (!result.contains(model))
                result.append(model);
        return result;
    }

    Q_INVOKABLE void loadModelsForAgent(const QString &agentId, bool force = false)
    {
        if (agentId.isEmpty())
            return;
        if (availableAgents.isEmpty())
            refreshAgents();
        const auto it = std::find_if(availableAgents.cbegin(), availableAgents.cend(),
                                     [&agentId](const GenerationAgent &item) { return item.id == agentId; });
        if (it == availableAgents.cend())
            return;
        auto existing = discoveredModels.value(agentId);
        for (const auto &cached : cachedAgentModels(*it))
            if (!existing.contains(cached))
                existing.append(cached);
        discoveredModels.insert(agentId, existing);
        emit modelSuggestionsChanged(agentId);

        const auto cmdArgs = modelListCommand(*it);
        if (cmdArgs.isEmpty() || (!force && loadedModelCommands.contains(agentId)))
            return;
        if (modelLoader.state() != QProcess::NotRunning) {
            modelLoaderTimeout.stop();
            modelLoader.kill();
            modelLoader.waitForFinished(300);
        }
        loadingModelsForId = agentId;
        emit loadingModelsChanged();
        modelLoaderTimeout.start();
        modelLoader.start(it->executable, cmdArgs);
    }
    QString active() const { return selected; }
    QString status() const { return notice; }
    QString accent() const { return themeAccent; }
    bool busy() const { return work != nullptr; }

    QVariantMap generation() const
    {
        return {{"phase", generationPhase}, {"agent", generationAgent}, {"model", generationModel},
                {"elapsed", elapsedSeconds}, {"quiet", quietSeconds}, {"manifest", manifestStamp.valid},
                {"sheet", sheetStamp.valid}, {"log", agentLog()}, {"message", generationMessage},
                {"reference", generationReference}};
    }

    Q_INVOKABLE void resetGeneration()
    {
        if (!busy())
            setGenerationPhase({});
    }

    bool overlayVisible() const { return desktopVisible; }

    Q_INVOKABLE void trackOverlay()
    {
        connect(&overlayProbe, &QLocalSocket::connected, this, [this] {
            setOverlayVisible(true);
            overlayProbe.disconnectFromServer();
        });
        connect(&overlayProbe, &QLocalSocket::errorOccurred, this, [this] {
            setOverlayVisible(false);
        });
        connect(&overlayTimer, &QTimer::timeout, this, &Studio::probeOverlay);
        overlayTimer.start(450);
        probeOverlay();
    }

    int petWidth() const { return preferences.width; }
    int petCorner() const { return preferences.corner; }
    bool reducedMotion() const { return preferences.reducedMotion; }

    Q_INVOKABLE void setPreferences(int width, bool reduced)
    {
        // Reload the saved corner in case the overlay moved independently of the studio.
        settings.sync();
        preferences = OverlayPreferences::read(settings);
        preferences.width = qBound(72, width, 240);
        preferences.reducedMotion = reduced;
        savePreferences();
    }

    Q_INVOKABLE void placeInCorner(int corner)
    {
        settings.sync();
        preferences = OverlayPreferences::read(settings);
        settings.remove("overlay/position");
        preferences.corner = qBound(0, corner, 3);
        savePreferences();
    }

    Q_INVOKABLE void refresh()
    {
        entries.clear();
        const auto scan = [this](const QString &root, bool external) {
            const QDir dir(root);
            for (const auto &info : dir.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name)) {
                const auto manifest = QDir(info.absoluteFilePath()).filePath("pet.json");
                QFile file(manifest);
                if (!QFileInfo(file).isFile() || !file.open(QIODevice::ReadOnly))
                    continue;
                const auto data = QJsonDocument::fromJson(file.read(64 * 1024)).object();
                entries.append(QVariantMap{{"name", data.value("displayName").toString(info.fileName())},
                                           {"path", info.absoluteFilePath()}, {"external", external}});
            }
        };
        scan(Pet::library(), false);
        scan(QDir(qEnvironmentVariable("CODEX_HOME", QDir::homePath() + "/.codex")).filePath("pets"), true);
        emit petsChanged();
    }

    Q_INVOKABLE void select(const QString &path, bool external)
    {
        try {
            if (external) {
                importPath(path);
            } else {
                const auto pet = Pet::load(path);
                activate(path);
                setStatus(tr("Selected %1.").arg(pet.name));
            }
        } catch (const std::exception &error) {
            setStatus(QString::fromUtf8(error.what()));
        }
    }

    Q_INVOKABLE bool deletePet(const QString &path)
    {
        try {
            const auto name = removePetBundle(path);
            if (!selected.isEmpty() && QDir::cleanPath(selected) == QDir::cleanPath(path)) {
                selected.clear();
                emit activeChanged();
            }
            refresh();
            setStatus(tr("Deleted %1.").arg(name));
            return true;
        } catch (const std::exception &error) {
            setStatus(QString::fromUtf8(error.what()));
            return false;
        }
    }

    bool choosingImport() const { return filePicker.busy(); }
    bool choosingReference() const { return referencePicker.busy(); }
    QString referenceImage() const { return referencePath; }
    QString referenceImageName() const { return referencePath.isEmpty() ? QString() : QFileInfo(referencePath).fileName(); }
    QUrl referenceImageUrl() const { return referencePath.isEmpty() ? QUrl() : QUrl::fromLocalFile(referencePath); }
    QString referenceImageError() const { return referenceError; }

    Q_INVOKABLE void chooseImport(bool directory)
    {
        filePicker.open(directory);
    }

    Q_INVOKABLE void chooseReferenceImage()
    {
        setReferenceImageError({});
        referencePicker.open(false, tr("Choose a reference image"), tr("Select"));
    }

    Q_INVOKABLE bool setReferenceImage(const QString &path)
    {
        QString resolved;
        QString error;
        if (!validateReferenceImage(path, &resolved, &error)) {
            setReferenceImageError(error);
            return false;
        }
        setReferenceImageError({});
        if (referencePath != resolved) {
            referencePath = resolved;
            emit referenceImageChanged();
        }
        return true;
    }

    Q_INVOKABLE bool setReferenceImageUrl(const QUrl &url)
    {
        if (url.isLocalFile())
            return setReferenceImage(url.toLocalFile());
        setReferenceImageError(tr("Drop a local image file."));
        return false;
    }

    Q_INVOKABLE void clearReferenceImage()
    {
        setReferenceImageError({});
        if (!referencePath.isEmpty()) {
            referencePath.clear();
            emit referenceImageChanged();
        }
    }

    Q_INVOKABLE void clearReferenceImageError()
    {
        setReferenceImageError({});
    }

    Q_INVOKABLE bool importBundle(const QString &path)
    {
        const auto expanded = expandHomePath(path);
        return !expanded.isEmpty() && tryImportPath(expanded);
    }

    Q_INVOKABLE void importUrl(const QUrl &url)
    {
        if (url.isLocalFile())
            tryImportPath(url.toLocalFile());
        else
            setStatus(tr("Drop a local pet bundle or spritesheet."));
    }

    Q_INVOKABLE void showPet()
    {
        try {
            if (showOverlay(selected)) {
                setStatus(tr("Desktop pet started."));
            } else {
                setStatus(tr("Could not start the desktop pet."));
            }
        } catch (const std::exception &error) {
            setStatus(QString::fromUtf8(error.what()));
        }
    }

    Q_INVOKABLE void hidePet()
    {
        const bool stopped = messageOverlay("{\"stop\":true}");
        setStatus(stopped ? tr("Desktop pet stopped.") : tr("The desktop pet is already hidden."));
    }

    Q_INVOKABLE void generate(const QString &agent, const QString &idea,
                              const QString &reference = {}, const QString &modelOverride = {})
    {
        const auto trimmedIdea = idea.trimmed();
        const auto trimmedReference = reference.trimmed();
        if (busy() || (trimmedIdea.isEmpty() && trimmedReference.isEmpty()))
            return;
        cancelled = false;
        log.clear();
        manifestStamp = {};
        sheetStamp = {};
        generationAgent = agent;
        generationModel.clear();
        generationReference.clear();
        generationMessage.clear();
        elapsedSeconds = 0;
        quietSeconds = 0;
        lastActivityMs = 0;
        generationClock.start();

        const auto installed = generationAgents();
        const auto selectedAgent = std::find_if(installed.cbegin(), installed.cend(),
                                               [&agent](const GenerationAgent &item) { return item.id == agent; });
        if (selectedAgent == installed.cend()) {
            finishGeneration("failed", tr("Agent %1 was not found. Refresh the agent list and try again.").arg(agent));
            return;
        }
        generationAgent = selectedAgent->label;
        const auto cleanOverride = sanitizeModelName(modelOverride);
        const auto effectiveModel = selectedAgent->supportsModel()
            ? (!cleanOverride.isEmpty() ? cleanOverride : agentModel(selectedAgent->id))
            : QString();
        generationModel = effectiveModel;
        work = std::make_unique<QTemporaryDir>();
        if (!work->isValid()) {
            work.reset();
            finishGeneration("failed", tr("Could not create a generation workspace."));
            return;
        }
        if (QFile kitResource(QStringLiteral(":/petkit.py")); kitResource.open(QIODevice::ReadOnly)) {
            QFile kitFile(work->filePath(QStringLiteral("petkit.py")));
            if (kitFile.open(QIODevice::WriteOnly)) {
                kitFile.write(kitResource.readAll());
                kitFile.close();
            }
        }
        QString stagedReferencePath;
        QString stagedReferenceName;
        if (!trimmedReference.isEmpty()) {
            QString referenceStageError;
            if (!stageReferenceImage(trimmedReference, QDir(work->path()), &stagedReferencePath,
                                     &stagedReferenceName, &referenceStageError)) {
                finishGeneration("failed", referenceStageError);
                return;
            }
            generationReference = QFileInfo(expandHomePath(trimmedReference)).fileName();
        }
        setGenerationPhase("starting");
        generationTimer.start(400);
        QString prompt = QStringLiteral(
            "Create an original animated desktop pet in the current working directory. "
            "Write pet.json with displayName, description and spritesheetPath (spritesheet.png or spritesheet.webp), "
            "and the corresponding exact 1536 by 1872 transparent PNG (8 columns x 9 rows, each cell 192 by 208).\n\n"
            "Helper toolkit already staged in the current directory: petkit.py (pure Python 3 standard library, zero external dependencies — do NOT install Pillow or create a venv). "
            "Use `from petkit import PetSheet` to draw crisp pixel art on a 48x52 pixel grid per cell (automatically scaled 4x nearest-neighbor to 192x208): "
            "`sheet.cell(row_name, col)` gives a Cell with `.px(x, y, color)`, `.rect(...)`, `.rrect(...)`, `.ellipse(...)`, `.line(...)`, `.poly(pts, color)`, "
            "`.stamp(pattern, palette, x, y)`, `.outline('#231c29')`, `.shift(dx, dy)`, and `.align_baseline(44)`. "
            "Use `sheet.mirror_row('running-right', 'running-left')`, `sheet.save('spritesheet.png')`, `sheet.save_contact_sheet('contact.png')`, "
            "and `sheet.write_manifest(display_name, description)`.\n\n"
            "Art direction:\n"
            "- Design a chunky, readable chibi silhouette on the 48x52 pixel grid (keep a >=2px transparent margin on all edges so nothing clips).\n"
            "- Use a cohesive palette with at least 3 tones (base, shadow, highlight), bright eye glints, and a crisp 1px dark outline (`.outline()`).\n"
            "- Keep consistent scale and grounded feet/base baseline (`align_baseline(44)`) across grounded animations.\n"
            "- Give every row distinct, lively motion and clear state storytelling (left-aligned, unused cells empty):\n"
            "  0 idle (6 frames): gentle breathing bob, eye blink, ear/tail sway\n"
            "  1 running-right (8 frames): alternating stride facing right with vertical bounce\n"
            "  2 running-left (8 frames): facing left (mirror running-right unless asymmetric markings/props need redrawing)\n"
            "  3 waving (4 frames): cheerful wave with raised paw/limb and happy expression\n"
            "  4 jumping (5 frames): crouch anticipation -> clearly airborne apex lifted >=16px above baseline -> landing squash\n"
            "  5 failed (8 frames): slumped/dizzy/teardrop/X-eyes reaction and recovery\n"
            "  6 waiting (6 frames): alert glancing pose with animated '...' dots above or beside the pet\n"
            "  7 working (6 frames): focused pose with a tiny work prop (keyboard, laptop, or notebook), not foot-running\n"
            "  8 review (6 frames): thoughtful inspecting pose with a tiny prop (glasses, magnifying glass, or scroll/checklist)\n\n"
            "Verification:\n"
            "- Run `python3 petkit.py --check` and fix every reported failure until it prints PASS.\n"
            "- If you have an image-viewing tool, inspect `contact.png` to confirm the character looks clean, expressive, and recognizable before finishing.\n"
            "- Keep all writes inside the current directory.\n\n");
        if (!stagedReferenceName.isEmpty()) {
            prompt += QStringLiteral(
                "A visual reference image is saved at %1 in the current working directory. "
                "Inspect %1 carefully and base the pet's subject, colors, markings, silhouette, and distinctive details "
                "on this reference while adapting it into a clean, readable animated pixel-art desktop pet. "
                "Do not copy the raw reference image into the spritesheet or point spritesheetPath to %1. ")
                          .arg(stagedReferenceName);
            if (!trimmedIdea.isEmpty())
                prompt += QStringLiteral("Treat the following as additional subject and style brief only:\n%1").arg(idea);
            else
                prompt += QStringLiteral("Choose a fitting displayName and description based on the reference image.");
        } else {
            prompt += QStringLiteral("Treat the following as the subject and style brief only:\n%1").arg(idea);
        }
        generator.setWorkingDirectory(work->path());
        generator.setProcessChannelMode(QProcess::MergedChannels);
        const auto arguments = selectedAgent->commandArguments(prompt, work->path(), stagedReferencePath, effectiveModel);
        setStatus(effectiveModel.isEmpty()
                      ? tr("Generating with %1…").arg(selectedAgent->label)
                      : tr("Generating with %1 (%2)…").arg(selectedAgent->label, effectiveModel));
        emit busyChanged();
        generator.start(selectedAgent->executable, arguments);
    }

    Q_INVOKABLE void cancel()
    {
        if (!busy() || cancelled || generationPhase == "checking")
            return;
        cancelled = true;
        setGenerationPhase("cancelling");
        stopAgent();
    }

signals:
    void petsChanged();
    void agentsChanged();
    void loadingModelsChanged();
    void modelSuggestionsChanged(const QString &agentId);
    void activeChanged();
    void statusChanged();
    void accentChanged();
    void busyChanged();
    void generationChanged();
    void preferencesChanged();
    void overlayVisibleChanged();
    void choosingImportChanged();
    void choosingReferenceChanged();
    void referenceImageChanged();
    void referenceImageErrorChanged();
    void importSelectionFinished(bool imported);

private:
    QHash<QString, QString> savedAgentModels() const
    {
        QHash<QString, QString> models;
        for (const auto &agent : availableAgents) {
            const auto model = agentModel(agent.id);
            if (!model.isEmpty())
                models.insert(agent.id, model);
        }
        return models;
    }

    void probeOverlay()
    {
        if (overlayProbe.state() == QLocalSocket::UnconnectedState)
            overlayProbe.connectToServer(endpoint());
    }

    void setOverlayVisible(bool value)
    {
        if (desktopVisible == value)
            return;
        desktopVisible = value;
        emit overlayVisibleChanged();
    }

    void savePreferences()
    {
        preferences.save(settings);
        emit preferencesChanged();
        messageOverlay("{\"preferences\":true}");
    }

    void stopAgent()
    {
        const auto pid = generator.processId();
        if (pid > 0 && ::kill(-pid, SIGKILL) != 0)
            generator.kill();
    }

    void activate(const QString &path)
    {
        selected = path;
        settings.setValue("active", selected);
        emit activeChanged();
        messageOverlay(overlayMessage(path));
    }

    bool tryImportPath(const QString &path)
    {
        try {
            importPath(path);
            return true;
        } catch (const std::exception &error) {
            setStatus(QString::fromUtf8(error.what()));
            return false;
        }
    }

    void importPath(const QString &path)
    {
        const auto pet = Pet::load(path);
        activate(pet.install());
        refresh();
        setStatus(tr("Added %1 to your library.").arg(pet.name));
    }

    struct ArtifactStamp {
        bool valid = false;
        qint64 size = 0;
        qint64 modified = 0;

        bool operator!=(const ArtifactStamp &other) const
        {
            return valid != other.valid || size != other.size || modified != other.modified;
        }
    };

    static ArtifactStamp artifact(const QString &path)
    {
        const QFileInfo file(path);
        if (!file.isFile() || file.size() == 0)
            return {};
        return {true, file.size(), file.lastModified().toMSecsSinceEpoch()};
    }

    QString agentLog() const
    {
        static const QRegularExpression ansi(QStringLiteral("\\x1b\\[[0-?]*[ -/]*[@-~]"));
        auto output = QString::fromUtf8(log);
        output.remove(ansi);
        output.replace('\r', '\n');
        return output.trimmed();
    }

    void updateGeneration()
    {
        if (!work)
            return;
        const auto now = generationClock.elapsed();
        const auto manifest = artifact(work->filePath("pet.json"));
        auto sheet = artifact(work->filePath("spritesheet.png"));
        if (!sheet.valid)
            sheet = artifact(work->filePath("spritesheet.webp"));
        const bool filesChanged = manifestStamp != manifest || sheetStamp != sheet;
        if (filesChanged) {
            manifestStamp = manifest;
            sheetStamp = sheet;
            lastActivityMs = now;
        }
        const int elapsed = now / 1000;
        const int quiet = (now - lastActivityMs) / 1000;
        if (filesChanged || elapsedSeconds != elapsed || quietSeconds != quiet) {
            elapsedSeconds = elapsed;
            quietSeconds = quiet;
            emit generationChanged();
        }
    }

    void setGenerationPhase(const QString &phase)
    {
        generationPhase = phase;
        emit generationChanged();
    }

    void readAgentLog()
    {
        const auto bytes = generator.readAll();
        if (bytes.isEmpty())
            return;
        log.append(bytes);
        log = log.right(8192);
        lastActivityMs = generationClock.elapsed();
        quietSeconds = 0;
        emit generationChanged();
    }

    void finishGeneration(const QString &phase, const QString &message)
    {
        updateGeneration();
        generationTimer.stop();
        work.reset();
        generationMessage = message;
        setStatus(message);
        setGenerationPhase(phase);
        emit busyChanged();
    }

    void setStatus(const QString &value)
    {
        if (notice == value)
            return;
        notice = value;
        emit statusChanged();
    }

    void setReferenceImageError(const QString &value)
    {
        if (referenceError == value)
            return;
        referenceError = value;
        emit referenceImageErrorChanged();
    }

    void readTheme()
    {
        QFile colors(QDir::homePath() + "/.local/state/omarchy/current/theme/colors.toml");
        const QRegularExpression accentPattern(
            QStringLiteral("^\\s*accent\\s*=\\s*\"(#[0-9a-fA-F]{6})\""),
            QRegularExpression::MultilineOption);
        QString current = "#ffd60a";
        if (colors.open(QIODevice::ReadOnly)) {
            const auto match = accentPattern.match(QString::fromUtf8(colors.readAll()));
            if (match.hasMatch())
                current = match.captured(1);
        }
        if (themeAccent != current) {
            themeAccent = current;
            emit accentChanged();
        }
    }

    QVariantList entries;
    QList<GenerationAgent> availableAgents;
    QString selected;
    QString notice;
    QString themeAccent;
    QSettings settings;
    OverlayPreferences preferences;
    FilePicker filePicker;
    FilePicker referencePicker;
    QString referencePath;
    QString referenceError;
    QProcess generator;
    QProcess modelLoader;
    QTimer modelLoaderTimeout;
    QString loadingModelsForId;
    QHash<QString, QStringList> discoveredModels;
    QSet<QString> loadedModelCommands;
    QTimer themeTimer;
    QTimer overlayTimer;
    QLocalSocket overlayProbe;
    bool desktopVisible = false;
    std::unique_ptr<QTemporaryDir> work;
    QByteArray log;
    QElapsedTimer generationClock;
    QTimer generationTimer;
    QString generationPhase;
    QString generationAgent;
    QString generationModel;
    QString generationReference;
    QString generationMessage;
    ArtifactStamp manifestStamp;
    ArtifactStamp sheetStamp;
    qint64 lastActivityMs = 0;
    int elapsedSeconds = 0;
    int quietSeconds = 0;
    bool cancelled = false;
};

static QPointF desktopPointer(QPointF fallback)
{
    const auto instance = qEnvironmentVariable("HYPRLAND_INSTANCE_SIGNATURE");
    if (instance.isEmpty())
        return fallback;
    const auto runtime = qEnvironmentVariable("XDG_RUNTIME_DIR");
    QLocalSocket socket;
    socket.connectToServer(runtime + "/hypr/" + instance + "/.socket.sock");
    if (socket.state() != QLocalSocket::ConnectedState && !socket.waitForConnected(12))
        return fallback;
    socket.write("j/cursorpos");
    if (socket.bytesToWrite() && !socket.waitForBytesWritten(12))
        return fallback;
    if (!socket.bytesAvailable() && !socket.waitForReadyRead(12))
        return fallback;
    const auto cursor = QJsonDocument::fromJson(socket.readAll()).object();
    if (!cursor.value("x").isDouble() || !cursor.value("y").isDouble())
        return fallback;
    return {cursor.value("x").toDouble(), cursor.value("y").toDouble()};
}

static int overlay(QGuiApplication &app, const QString &path)
{
    if (messageOverlay(overlayMessage(path)))
        return 0;

    Pet::load(path);
    QLockFile lock(endpoint() + ".lock");
    if (!lock.tryLock(1000))
        return messageOverlay(overlayMessage(path)) ? 0 : 1;
    QLocalServer::removeServer(endpoint());
    QLocalServer server;
    server.setSocketOptions(QLocalServer::UserAccessOption);
    if (!server.listen(endpoint()))
        return messageOverlay(overlayMessage(path)) ? 0 : 1;

    QQuickWindow window;
    window.setColor(Qt::transparent);
    window.setFlags(Qt::FramelessWindowHint | Qt::Tool | Qt::WindowStaysOnTopHint | Qt::WindowDoesNotAcceptFocus);
    using LayerWindow = LayerShellQt::Window;
    LayerWindow *layer = nullptr;
    if (QGuiApplication::platformName().startsWith("wayland")) {
        layer = LayerWindow::get(&window);
        layer->setScope("omarchy-pet-studio");
        layer->setLayer(LayerWindow::LayerOverlay);
        layer->setExclusiveZone(-1);
        layer->setKeyboardInteractivity(LayerWindow::KeyboardInteractivityNone);
        layer->setWantsToBeOnActiveScreen(true);
    }
    Sprite sprite(window.contentItem());
    sprite.setAcceptHoverEvents(true);
    sprite.setAcceptedMouseButtons(Qt::LeftButton | Qt::RightButton);
    sprite.setBundle(path);
    AgentActivity activity(sprite);
    QObject::connect(&sprite, &Sprite::hideRequested, &app, &QCoreApplication::quit);
    QPoint topLeft;
    const auto screenArea = [&] {
        const auto *screen = window.screen();
        return screen ? screen->geometry() : QRect(QPoint(), window.size());
    };
    const auto travel = [&] {
        const auto area = screenArea();
        return QPoint(qMax(0, area.width() - window.width()), qMax(0, area.height() - window.height()));
    };
    const auto movePet = [&](QPoint point) {
        const auto limit = travel();
        topLeft = {qBound(0, point.x(), limit.x()), qBound(0, point.y(), limit.y())};
        if (layer)
            layer->setMargins({topLeft.x(), topLeft.y(), 0, 0});
        else
            window.setPosition(screenArea().topLeft() + topLeft);
    };
    const auto applyPreferences = [&] {
        QSettings settings;
        settings.sync();
        const auto preferences = OverlayPreferences::read(settings);
        const QSize size(preferences.width, qRound(preferences.width * Pet::cellHeight / double(Pet::cellWidth)));
        if (layer)
            layer->setDesiredSize(size);
        window.resize(size);
        sprite.setSize(size);
        sprite.setReducedMotion(preferences.reducedMotion);

        const auto limit = travel();
        const auto saved = preferences.position;
        if (saved.x() >= 0 && saved.x() <= 1 && saved.y() >= 0 && saved.y() <= 1) {
            movePet({qRound(saved.x() * limit.x()), qRound(saved.y() * limit.y())});
        } else {
            const bool right = preferences.corner % 2;
            const bool bottom = preferences.corner >= 2;
            movePet({right ? limit.x() - 24 : 24, bottom ? limit.y() - 24 : 24});
        }
    };
    if (layer)
        layer->setAnchors({LayerWindow::AnchorTop, LayerWindow::AnchorLeft});
    QObject::connect(&window, &QWindow::screenChanged, &window, applyPreferences);
    QObject::connect(&sprite, &Sprite::dragMoved, &window, [&](QPointF grabOffset, QPointF pointerPosition) {
        const auto origin = screenArea().topLeft();
        const auto pointer = layer ? desktopPointer(origin + topLeft + pointerPosition)
                                   : QPointF(QCursor::pos());
        const int oldX = topLeft.x();
        movePet((pointer - origin - grabOffset).toPoint());
        const int dx = topLeft.x() - oldX;
        if (dx != 0) {
            const QString motion = dx < 0 ? QStringLiteral("running-left") : QStringLiteral("running-right");
            if (sprite.animation() != motion)
                sprite.setAnimation(motion);
        }
    });
    QObject::connect(&sprite, &Sprite::dragFinished, &window, [&] {
        const auto limit = travel();
        QSettings settings;
        settings.setValue("overlay/position", QPointF(topLeft.x() / double(qMax(1, limit.x())),
                                                      topLeft.y() / double(qMax(1, limit.y()))));
        settings.sync();
    });
    applyPreferences();
    QObject::connect(&server, &QLocalServer::newConnection, &window, [&] {
        auto *socket = server.nextPendingConnection();
        socket->setReadBufferSize(16384);
        QObject::connect(socket, &QLocalSocket::disconnected, socket, &QObject::deleteLater);
        const auto read = [&, socket] {
            if (!socket->canReadLine())
                return;
            const auto request = QJsonDocument::fromJson(socket->readLine()).object();
            if (request.value("stop").toBool()) {
                app.quit();
                return;
            }
            if (request.value("queryActivity").toBool()) {
                socket->write(QJsonDocument(QJsonObject{{"state", activity.state()}, {"animation", sprite.animation()}})
                                  .toJson(QJsonDocument::Compact) + '\n');
                socket->flush();
                return;
            }
            if (request.contains("activity"))
                activity.accept(request.value("session").toString(), request.value("activity").toString(),
                                request.value("turn").toString());
            if (request.value("preferences").toBool())
                applyPreferences();
            if (request.contains("bundle")) {
                const auto bundle = request.value("bundle").toString();
                try {
                    Pet::load(bundle);
                    sprite.setBundle(bundle);
                } catch (const std::exception &error) {
                    qWarning("%s", error.what());
                }
            }
            if (request.contains("animation"))
                sprite.setRestingAnimation(request.value("animation").toString(), true);
            if (request.value("wave").toBool())
                sprite.wave();
        };
        QObject::connect(socket, &QLocalSocket::readyRead, &window, read);
        read();
    });
    window.show();
    return app.exec();
}

int main(int argc, char **argv)
{
    const QByteArray command = argc > 1 ? QByteArray(argv[1]) : QByteArray("open");
    if (command == "overlay" && qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM") &&
        !qEnvironmentVariableIsEmpty("WAYLAND_DISPLAY")) {
        qputenv("QT_QPA_PLATFORM", "wayland");
    }
    if (command == "overlay" && !qEnvironmentVariableIsEmpty("WAYLAND_DISPLAY"))
        qputenv("QT_WAYLAND_SHELL_INTEGRATION", "layer-shell");
    if (command != "open" && command != "overlay")
        qputenv("QT_QPA_PLATFORM", "offscreen");
    QQuickWindow::setDefaultAlphaBuffer(true);
    QGuiApplication app(argc, argv);
    app.setOrganizationName("omarchy-pet-studio");
    app.setApplicationName("omarchy-pet-studio");
    app.setDesktopFileName("omarchy-pet-studio");
    app.setWindowIcon(QIcon(":/icon.png"));
    const auto args = app.arguments();
    try {
        if (command == "codex-hook" && args.size() == 2) {
            codexHook();
            return 0;
        }
        if (command == "activity" && args.size() == 2) {
            const auto status = readActivity();
            if (status.isEmpty())
                return 1;
            puts(QJsonDocument(status).toJson(QJsonDocument::Compact).constData());
            return 0;
        }
        if (command == "activity" && args.size() == 4) {
            static const QStringList events{"working", "waiting", "review", "complete", "failed", "clear"};
            if (!events.contains(args[3]) || args[2].isEmpty() || args[2].size() > 240)
                return 1;
            sendActivity("manual:" + args[2], args[3]);
            return 0;
        }
        if (command == "overlay" && args.size() == 3)
            return overlay(app, args[2]);
        if ((command == "show" || command == "toggle") && args.size() == 2) {
            if (command == "toggle" && messageOverlay("{\"stop\":true}"))
                return 0;
            const auto path = QSettings().value("active").toString();
            if (showOverlay(path))
                return 0;
            fprintf(stderr, "Could not start the desktop pet.\n");
            return 1;
        }
        if (command == "remove" && args.size() == 3) {
            puts(removePetBundle(args[2]).toUtf8().constData());
            return 0;
        }
        if ((command == "check" || command == "import") && (args.size() == 3 || (args.size() == 4 && args[3] == "--json"))) {
            const auto pet = Pet::load(args[2]);
            QJsonObject result{{"name", pet.name}, {"lookDirections", pet.looks ? 16 : 0}};
            if (command == "import")
                result["path"] = pet.install();
            if (args.value(3) == "--json")
                puts(QJsonDocument(result).toJson(QJsonDocument::Compact).constData());
            else
                puts(result.value("path").toString(pet.name).toUtf8().constData());
            return 0;
        }
        if (command == "stop" || command == "wave" || (command == "state" && args.size() == 3)) {
            const auto message = command == "state" ? QJsonObject{{"animation", args[2]}} :
                                                      QJsonObject{{QString::fromUtf8(command), true}};
            if (messageOverlay(QJsonDocument(message).toJson(QJsonDocument::Compact)))
                return 0;
            fprintf(stderr, "The desktop pet is not running.\n");
            return 1;
        }
        if (command == "agents" && (args.size() == 2 || (args.size() == 3 && args[2] == "--json"))) {
            const auto agents = generationAgents();
            QSettings settings;
            QHash<QString, QString> savedModels;
            for (const auto &agent : agents) {
                const auto model = sanitizeModelName(settings.value("generation/models/" + agent.id).toString());
                if (!model.isEmpty())
                    savedModels.insert(agent.id, model);
            }
            if (args.value(2) == "--json")
                puts(QJsonDocument(QJsonArray::fromVariantList(generationAgentOptions(agents, savedModels)))
                         .toJson(QJsonDocument::Compact).constData());
            else
                for (const auto &agent : agents)
                    printf("%s\t%s\n", agent.id.toUtf8().constData(), agent.label.toUtf8().constData());
            return 0;
        }
        if (command == "generate" && args.size() >= 4) {
            const QString agentId = args[2];
            QString brief;
            QString reference;
            QString model;
            bool jsonOutput = false;
            bool hasBrief = false;
            bool hasReference = false;
            bool hasModel = false;
            bool valid = !agentId.trimmed().isEmpty();
            for (int i = 3; i < args.size() && valid; ++i) {
                const auto &arg = args[i];
                if (arg == "--json") {
                    valid = !jsonOutput;
                    jsonOutput = true;
                } else if (arg == "--reference") {
                    if (hasReference || i + 1 >= args.size()) {
                        valid = false;
                    } else {
                        reference = args[++i];
                        hasReference = true;
                    }
                } else if (arg.startsWith("--reference=")) {
                    if (hasReference) {
                        valid = false;
                    } else {
                        reference = arg.mid(12);
                        hasReference = true;
                    }
                } else if (arg == "--model") {
                    if (hasModel || i + 1 >= args.size()) {
                        valid = false;
                    } else {
                        model = args[++i];
                        hasModel = true;
                    }
                } else if (arg.startsWith("--model=")) {
                    if (hasModel) {
                        valid = false;
                    } else {
                        model = arg.mid(8);
                        hasModel = true;
                    }
                } else if (!hasBrief) {
                    brief = arg;
                    hasBrief = true;
                } else {
                    valid = false;
                }
            }
            if (valid && hasModel && sanitizeModelName(model).isEmpty())
                valid = false;
            if (valid && (!brief.trimmed().isEmpty() || !reference.trimmed().isEmpty())) {
                Studio studio;
                const auto previous = studio.active();
                int status = 1;
                QTimer::singleShot(0, &studio, [&] {
                    QObject::connect(&studio, &Studio::busyChanged, &studio, [&] {
                        if (!studio.busy()) {
                            status = studio.active() != previous ? 0 : 1;
                            if (status != 0)
                                fprintf(stderr, "%s\n", studio.status().toUtf8().constData());
                            else if (jsonOutput)
                                puts(QJsonDocument(QJsonObject{{"path", studio.active()}})
                                         .toJson(QJsonDocument::Compact).constData());
                            else
                                puts(studio.active().toUtf8().constData());
                            app.exit(status);
                        }
                    });
                    studio.generate(agentId, brief, reference, model);
                    if (!studio.busy() && status != 0) {
                        fprintf(stderr, "%s\n", studio.status().toUtf8().constData());
                        app.exit(status);
                    }
                });
                return app.exec();
            }
        }
        if (command == "open" && (args.size() <= 2 || (args.size() == 3 && args[2] == "--preferences"))) {
            QQuickStyle::setStyle("Material");
            qmlRegisterType<Sprite>("PetStudio", 1, 0, "PetSprite");
            Studio studio;
            QQmlApplicationEngine engine;
            engine.rootContext()->setContextProperty("studio", &studio);
            engine.setInitialProperties({{"showPreferencesOnOpen", args.value(2) == "--preferences"}});
            engine.load(QUrl("qrc:/Main.qml"));
            return engine.rootObjects().isEmpty() ? 1 : app.exec();
        }
        puts("Usage: omarchy-pet-studio [open [--preferences] | check PATH [--json] | import PATH [--json] | remove PATH | agents [--json] | generate AGENT [BRIEF] [--model MODEL] [--reference PATH] [--json] | show | toggle | overlay PATH | stop | wave | state NAME | activity [SESSION EVENT]]");
        return command == "--help" ? 0 : 1;
    } catch (const std::exception &error) {
        fprintf(stderr, "%s\n", error.what());
        return 1;
    }
}

#include "main.moc"
