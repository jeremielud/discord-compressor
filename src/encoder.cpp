#include "encoder.h"
#include "lang.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>

namespace {
constexpr int kMaxAttempts = 4;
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
    m_toneMap = false;

    m_ffmpeg = QStandardPaths::findExecutable(QStringLiteral("ffmpeg"));
    const QString ffprobe = QStandardPaths::findExecutable(QStringLiteral("ffprobe"));
    if (m_ffmpeg.isEmpty() || ffprobe.isEmpty()) {
        finish(Failed, {}, L("ffmpeg is not installed.", "ffmpeg n'est pas installé."));
        return;
    }

    run(ffprobe, {"-v", "error", "-of", "json", "-show_format", "-show_streams", m_input}, [this] {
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
        if (!m_passLogs->isValid() || !QFileInfo(QFileInfo(m_output).path()).isWritable()) {
            m_partial.clear();
            finish(Failed, {}, L("Cannot write to this folder.", "Impossible d'écrire dans ce dossier."));
            return;
        }
        emit planned(m_plan.summary());
        if (!m_info.hdr) {
            startPass(1);
            return;
        }
        // HDR shown as is looks washed out. Not every ffmpeg build has the filter that converts it.
        run(m_ffmpeg, {"-hide_banner", "-filters"}, [this] {
            m_toneMap = m_stdout.contains(" zscale ") && m_stdout.contains(" tonemap ");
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
    if (m_toneMap)
        filters << "zscale=t=linear:npl=100" << "format=gbrpf32le" << "zscale=p=bt709"
                << "tonemap=hable:desat=0" << "zscale=t=bt709:m=bt709:r=tv";
    filters << QStringLiteral("scale=%1:%2:flags=lanczos").arg(m_plan.width).arg(m_plan.height)
            << "format=yuv420p";

    QStringList args{"-v", "error", "-nostats", "-progress", "pipe:1", "-y", "-i", m_input,
                     "-map", QStringLiteral("0:%1").arg(m_info.videoIndex),
                     "-vf", filters.join(QLatin1Char(',')),
                     "-c:v", "libx264", "-preset", "slow",
                     "-b:v", QStringLiteral("%1k").arg(m_plan.videoKbps),
                     "-pass", QString::number(pass), "-passlogfile", m_passLogs->filePath("x264")};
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
