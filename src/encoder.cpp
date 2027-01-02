#include "encoder.h"
#include "lang.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>

namespace {
constexpr int kMaxAttempts = 4;

QString findTool(const QString &name)
{
#ifdef Q_OS_WIN
    // The Windows package comes with its own ffmpeg, next to the program.
    const QString bundled = QStandardPaths::findExecutable(name, {QCoreApplication::applicationDirPath()});
    if (!bundled.isEmpty())
        return bundled;
#endif
    return QStandardPaths::findExecutable(name);
}

// Permissions do not tell the whole story, least of all on Windows: try.
bool canCreate(const QString &path)
{
    return QFile(path).open(QIODevice::WriteOnly);
}
}

Encoder::Encoder(QObject *parent)
    : QObject(parent)
{
}

Encoder::~Encoder()
{
    if (m_process) {
        m_process->disconnect(this);
        m_process->kill();
        m_process->waitForFinished(3000);
    }
    if (!m_partial.isEmpty())
        QFile::remove(m_partial);
}

QString Encoder::outputPathFor(const QString &input)
{
    const QFileInfo info(input);
    const QString base = info.absoluteDir().filePath(info.completeBaseName() + QStringLiteral("_discord"));
    QString path = base + QStringLiteral(".mp4");
    for (int n = 2; QFileInfo::exists(path); ++n)
        path = QStringLiteral("%1 (%2).mp4").arg(base).arg(n);
    return path;
}

void Encoder::start(const QString &input, qint64 maxBytes)
{
    if (m_running)
        return;
    m_running = true;
    m_input = QFileInfo(input).absoluteFilePath();
    m_maxBytes = maxBytes;
    m_attempt = 0;
    m_pass = 0;
    m_toneMap = NoToneMap;

    m_ffmpeg = findTool(QStringLiteral("ffmpeg"));
    const QString ffprobe = findTool(QStringLiteral("ffprobe"));
    if (m_ffmpeg.isEmpty() || ffprobe.isEmpty()) {
        finish(Failed, {}, L("ffmpeg is not installed.", "ffmpeg n'est pas installé."));
        return;
    }

    run(ffprobe, {"-v", "error", "-of", "json", "-show_format", "-show_streams", m_input}, [this, ffprobe] {
        const QString error = MediaInfo::parse(m_stdout, m_info);
        if (!error.isEmpty()) {
            finish(Failed, {}, error);
            return;
        }
        if (m_info.size <= m_maxBytes && m_info.playable) {
            finish(AlreadyFits, m_input);
            return;
        }
        m_plan = EncodePlan::make(m_info, m_maxBytes);
        if (!m_plan.possible) {
            finish(Failed, {}, L("Too long to fit in %1.", "Trop longue pour tenir dans %1.").arg(megabytes(m_maxBytes)));
            return;
        }
        m_passLogs = std::make_unique<QTemporaryDir>();
        m_output = outputPathFor(m_input);
        m_partial = m_output + QStringLiteral(".part");
        if (!m_passLogs->isValid() || !canCreate(m_partial)) {
            m_partial.clear();
            finish(Failed, {}, L("Cannot write to this folder.", "Impossible d'écrire dans ce dossier."));
            return;
        }
        emit planned(m_plan.summary());
        if (!m_info.maybeHdr) {
            chooseToneMap();
            return;
        }
        // Some files only say that they are HDR inside the pictures: look at the first one.
        run(ffprobe, {"-v", "error", "-select_streams", QString::number(m_info.videoIndex), "-read_intervals", "%+#1",
                      "-show_entries", "frame=color_transfer", "-of", "default=nw=1:nk=1", m_input}, [this] {
            m_info.hdr = MediaInfo::isHdrTransfer(QString::fromUtf8(m_stdout).section('\n', 0, 0).trimmed());
            chooseToneMap();
        });
    });
}

// HDR shown as is looks washed out. Recent versions of ffmpeg convert it while scaling, older
// ones need zscale, which is not in every build. With neither, the HDR tags are kept.
void Encoder::chooseToneMap()
{
    if (!m_info.hdr) {
        startPass(1);
        return;
    }
    run(m_ffmpeg, {"-hide_banner", "-h", "filter=scale"}, [this] {
        if (m_stdout.contains(" out_transfer ")) {
            m_toneMap = ScaleToneMap;
            startPass(1);
            return;
        }
        run(m_ffmpeg, {"-hide_banner", "-filters"}, [this] {
            if (m_stdout.contains(" zscale ") && m_stdout.contains(" tonemap "))
                m_toneMap = ZscaleToneMap;
            startPass(1);
        });
    });
}

void Encoder::run(const QString &program, const QStringList &args, std::function<void()> next)
{
    m_stdout.clear();
    auto *process = new QProcess(this);
    m_process = process;
    process->setStandardInputFile(QProcess::nullDevice());

    connect(process, &QProcess::readyReadStandardOutput, this, &Encoder::readProgress);
    connect(process, &QProcess::errorOccurred, this, [this, process](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart)
            return; // finished() follows
        process->deleteLater();
        m_process = nullptr;
        finish(Failed, {}, process->errorString());
    });
    connect(process, &QProcess::finished, this, [this, process, next](int code, QProcess::ExitStatus status) {
        process->deleteLater();
        readProgress();
        m_process = nullptr;
        if (status == QProcess::NormalExit && code == 0) {
            next();
            return;
        }
        const QString error = QString::fromUtf8(process->readAllStandardError()).trimmed();
        if (error.contains("Unknown encoder 'libx264'")) {
            finish(Failed, {}, L("This ffmpeg has no x264 encoder: install the full version.",
                                 "Ce ffmpeg n'a pas l'encodeur x264 : installe la version complète."));
            return;
        }
        finish(Failed, {}, error.isEmpty() ? L("ffmpeg stopped unexpectedly.", "ffmpeg s'est arrêté de façon inattendue.")
                                           : error.right(600));
    });
    process->start(program, args);
}

void Encoder::startPass(int pass)
{
    m_pass = pass;

    QStringList filters;
    if (m_plan.fpsReduced)
        filters << QStringLiteral("fps=%1").arg(m_plan.fps, 0, 'f', 3);
    if (m_toneMap == ZscaleToneMap)
        filters << "zscale=t=linear:npl=100" << "format=gbrpf32le" << "zscale=p=bt709"
                << "tonemap=hable:desat=0" << "zscale=t=bt709:m=bt709:r=tv";
    QString scale = QStringLiteral("scale=%1:%2:flags=lanczos").arg(m_plan.width).arg(m_plan.height);
    if (m_toneMap == ScaleToneMap)
        scale += ":out_transfer=bt709:out_primaries=bt709:out_color_matrix=bt709:out_range=tv:intent=perceptual";
    filters << scale << "format=yuv420p";

    QStringList args{"-v", "error", "-nostats", "-progress", "pipe:1", "-y", "-i", m_input,
                     "-map", QStringLiteral("0:%1").arg(m_info.videoIndex),
                     "-vf", filters.join(QLatin1Char(',')),
                     // Both passes must see the same frames. By default the "null" output of the first
                     // one counts them differently, and ffmpeg 6 then fails or hangs.
                     "-fps_mode", "vfr",
                     "-c:v", "libx264", "-preset", "slow",
                     "-b:v", QStringLiteral("%1k").arg(m_plan.videoKbps),
                     "-pass:v", QString::number(pass), "-passlogfile:v", m_passLogs->filePath("x264")};
    if (pass == 1) {
        args << "-an" << "-f" << "null" << QProcess::nullDevice();
    } else {
        if (m_info.audioIndex >= 0)
            args << "-map" << QStringLiteral("0:%1").arg(m_info.audioIndex)
                 << "-c:a" << "aac" << "-ac" << "2" << "-b:a" << QStringLiteral("%1k").arg(m_plan.audioKbps);
        // Phones store the GPS position in the metadata: none of it is kept.
        args << "-map_metadata" << "-1" << "-map_chapters" << "-1"
             << "-movflags" << "+faststart" << "-f" << "mp4" << m_partial;
    }
    run(m_ffmpeg, args, [this] {
        if (m_pass == 1)
            startPass(2);
        else
            checkSize();
    });
}

void Encoder::readProgress()
{
    if (!m_process)
        return;
    m_stdout += m_process->readAllStandardOutput();
    if (m_pass == 0)
        return;

    for (int end; (end = m_stdout.indexOf('\n')) >= 0; m_stdout.remove(0, end + 1)) {
        const QByteArray line = m_stdout.left(end).trimmed();
        if (!line.startsWith("out_time_us="))
            continue;
        const double done = qBound(0.0, line.mid(12).toLongLong() / 1e6 / m_info.duration, 1.0);
        // The first pass is an analysis, about three times faster than the second.
        emit progress(static_cast<int>(m_pass == 1 ? done * 25 : 25 + done * 74));
    }
}

void Encoder::checkSize()
{
    const qint64 size = QFileInfo(m_partial).size();
    if (size > m_maxBytes) {
        const double audioBytes = m_plan.audioKbps * 125.0 * m_info.duration;
        const double ratio = (m_maxBytes - audioBytes) / (size - audioBytes) * 0.98;
        const int kbps = static_cast<int>(m_plan.videoKbps * ratio);
        if (++m_attempt >= kMaxAttempts || kbps < 10) {
            finish(Failed, {}, L("Could not get below %1.", "Impossible de descendre sous %1.").arg(megabytes(m_maxBytes)));
            return;
        }
        m_plan.videoKbps = kbps;
        startPass(2);
        return;
    }
    // rename() refuses to overwrite a file that appeared in the meantime.
    if (QFile::exists(m_output))
        m_output = outputPathFor(m_input);
    if (!QFile::rename(m_partial, m_output)) {
        finish(Failed, {}, L("Cannot write to this folder.", "Impossible d'écrire dans ce dossier."));
        return;
    }
    emit progress(100);
    finish(Done, m_output);
}

void Encoder::cancel()
{
    if (!m_running)
        return;
    if (m_process) {
        m_process->disconnect(this);
        m_process->kill();
        m_process->waitForFinished(3000);
        m_process->deleteLater();
        m_process = nullptr;
    }
    finish(Cancelled);
}

void Encoder::finish(Outcome outcome, const QString &path, const QString &message)
{
    if (!m_partial.isEmpty())
        QFile::remove(m_partial);
    m_partial.clear();
    m_passLogs.reset();
    m_running = false;
    emit finished(outcome, path, message);
}
