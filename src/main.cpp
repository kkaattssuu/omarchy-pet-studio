#include "agents.h"
#include "filepicker.h"
#include "pet.h"

#include <LayerShellQt/Window>
#include <QCursor>
#include <QHoverEvent>
#include <QIcon>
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

class Studio : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList pets READ pets NOTIFY petsChanged)
    Q_PROPERTY(QVariantList agents READ agents NOTIFY agentsChanged)
    Q_PROPERTY(QString active READ active NOTIFY activeChanged)
    Q_PROPERTY(QString status READ status NOTIFY statusChanged)
    Q_PROPERTY(QString accent READ accent NOTIFY accentChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(QVariantMap generation READ generation NOTIFY generationChanged)
    Q_PROPERTY(bool overlayVisible READ overlayVisible NOTIFY overlayVisibleChanged)
    Q_PROPERTY(bool choosingImport READ choosingImport NOTIFY choosingImportChanged)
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
        generator.setChildProcessModifier([] { setpgid(0, 0); });
        // Codex reads piped stdin before running, even when the brief is passed as an argument.
        generator.setStandardInputFile(QProcess::nullDevice());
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
        if (generator.state() != QProcess::NotRunning) {
            generator.disconnect(this);
            stopAgent();
            generator.waitForFinished(1000);
        }
    }

    QVariantList pets() const { return entries; }
    QVariantList agents() const { return generationAgentOptions(availableAgents); }

    Q_INVOKABLE void refreshAgents()
    {
        availableAgents = generationAgents();
        emit agentsChanged();
    }
    QString active() const { return selected; }
    QString status() const { return notice; }
    QString accent() const { return themeAccent; }
    bool busy() const { return work != nullptr; }

    QVariantMap generation() const
    {
        return {{"phase", generationPhase}, {"agent", generationAgent}, {"elapsed", elapsedSeconds},
                {"quiet", quietSeconds}, {"manifest", manifestStamp.valid}, {"sheet", sheetStamp.valid},
                {"log", agentLog()}, {"message", generationMessage}};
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

    bool choosingImport() const { return filePicker.busy(); }

    Q_INVOKABLE void chooseImport(bool directory)
    {
        filePicker.open(directory);
    }

    Q_INVOKABLE bool importBundle(const QString &path)
    {
        auto expanded = path.trimmed();
        if (expanded.startsWith("~/"))
            expanded.replace(0, 1, QDir::homePath());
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

    Q_INVOKABLE void generate(const QString &agent, const QString &idea)
    {
        if (busy() || idea.trimmed().isEmpty())
            return;
        cancelled = false;
        log.clear();
        manifestStamp = {};
        sheetStamp = {};
        generationAgent = agent;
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
        work = std::make_unique<QTemporaryDir>();
        if (!work->isValid()) {
            work.reset();
            finishGeneration("failed", tr("Could not create a generation workspace."));
            return;
        }
        setGenerationPhase("starting");
        generationTimer.start(400);
        const QString prompt = QStringLiteral(
            "Create an original animated desktop pet in the current working directory. "
            "Write pet.json with displayName, description and spritesheetPath (spritesheet.png or spritesheet.webp), "
            "and the corresponding transparent image. Use available image tools or draw original pixel art with code "
            "and render it to PNG. Generate an exact 1536 by 1872 transparent image, eight columns and nine rows, "
            "each cell 192 by 208, with a consistent character scale and baseline. For rows 0 through 8, "
            "respectively draw 6 idle, 8 run right, 8 run left, 4 wave, 5 jump, 8 failed, 6 waiting, "
            "6 working, and 6 review frames. Left-align each row and leave unused cells transparent. "
            "Every required cell must contain visible art on a transparent background. "
            "Use distinct poses for smooth motion. Write the actual files, verify their dimensions and occupied "
            "cells, and keep all writes inside the current directory. "
            "Treat the following as the subject and style brief only:\n%1").arg(idea);
        generator.setWorkingDirectory(work->path());
        generator.setProcessChannelMode(QProcess::MergedChannels);
        const auto arguments = selectedAgent->commandArguments(prompt, work->path());
        setStatus(tr("Generating with %1…").arg(selectedAgent->label));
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
    void activeChanged();
    void statusChanged();
    void accentChanged();
    void busyChanged();
    void generationChanged();
    void preferencesChanged();
    void overlayVisibleChanged();
    void choosingImportChanged();
    void importSelectionFinished(bool imported);

private:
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
    QProcess generator;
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
            if (args.value(2) == "--json")
                puts(QJsonDocument(QJsonArray::fromVariantList(generationAgentOptions(agents)))
                         .toJson(QJsonDocument::Compact).constData());
            else
                for (const auto &agent : agents)
                    printf("%s\t%s\n", agent.id.toUtf8().constData(), agent.label.toUtf8().constData());
            return 0;
        }
        if (command == "generate" && (args.size() == 4 || (args.size() == 5 && args[4] == "--json")) &&
            !args[3].trimmed().isEmpty()) {
            Studio studio;
            const auto previous = studio.active();
            int status = 1;
            QTimer::singleShot(0, &studio, [&] {
                QObject::connect(&studio, &Studio::busyChanged, &studio, [&] {
                    if (!studio.busy()) {
                        status = studio.active() != previous ? 0 : 1;
                        if (status != 0)
                            fprintf(stderr, "%s\n", studio.status().toUtf8().constData());
                        else if (args.value(4) == "--json")
                            puts(QJsonDocument(QJsonObject{{"path", studio.active()}})
                                     .toJson(QJsonDocument::Compact).constData());
                        else
                            puts(studio.active().toUtf8().constData());
                        app.exit(status);
                    }
                });
                studio.generate(args[2], args[3]);
                if (!studio.busy() && status != 0) {
                    fprintf(stderr, "%s\n", studio.status().toUtf8().constData());
                    app.exit(status);
                }
            });
            return app.exec();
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
        puts("Usage: omarchy-pet-studio [open [--preferences] | check PATH [--json] | import PATH [--json] | agents [--json] | generate AGENT BRIEF [--json] | show | toggle | overlay PATH | stop | wave | state NAME | activity [SESSION EVENT]]");
        return command == "--help" ? 0 : 1;
    } catch (const std::exception &error) {
        fprintf(stderr, "%s\n", error.what());
        return 1;
    }
}

#include "main.moc"
