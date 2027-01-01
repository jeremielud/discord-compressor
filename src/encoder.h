#pragma once

#include "plan.h"

#include <QObject>
#include <QProcess>
#include <QTemporaryDir>

#include <functional>
#include <memory>

// Drives ffprobe and ffmpeg: probe, two x264 passes, then a size check.
// If the result is too big, the second pass is redone with a lower bitrate.
class Encoder : public QObject
{
    Q_OBJECT

public:
    enum Outcome { Done, AlreadyFits, Failed, Cancelled };
    Q_ENUM(Outcome)

    explicit Encoder(QObject *parent = nullptr);
    ~Encoder() override;

    void start(const QString &input, qint64 maxBytes);
    void cancel();
    bool isRunning() const { return m_running; }

    // "clip.mkv" gives "clip_discord.mp4", or "clip_discord (2).mp4" if that exists.
    static QString outputPathFor(const QString &input);

signals:
    void planned(const QString &summary);
    void progress(int percent);
    // path: the file to send. message: the reason of a failure.
    void finished(Encoder::Outcome outcome, const QString &path, const QString &message);

private:
    void run(const QString &program, const QStringList &args, std::function<void()> next);
    void chooseToneMap();
    void startPass(int pass);
    void checkSize();
    void readProgress();
    void finish(Outcome outcome, const QString &path = QString(), const QString &message = QString());

    QProcess *m_process = nullptr;
    std::unique_ptr<QTemporaryDir> m_passLogs;
    QString m_ffmpeg;
    QString m_input;
    QString m_output;
    QString m_partial;
    qint64 m_maxBytes = 0;
    MediaInfo m_info;
    EncodePlan m_plan;
    enum { NoToneMap, ScaleToneMap, ZscaleToneMap } m_toneMap = NoToneMap;
    bool m_running = false;
    int m_pass = 0;
    int m_attempt = 0;
    QByteArray m_stdout;
};
