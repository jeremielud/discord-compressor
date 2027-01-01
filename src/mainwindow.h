#pragma once

#include "encoder.h"

#include <QMainWindow>
#include <QTreeWidget>

class DropZone;
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QProgressBar;
class QPushButton;

// List of videos. Finished ones can be dragged straight into Discord.
class JobList : public QTreeWidget
{
    Q_OBJECT

public:
    enum { InputRole = Qt::UserRole, OutputRole, LimitRole, StateRole };
    enum State { Waiting, Running, Ready, Error };

    using QTreeWidget::QTreeWidget;

protected:
    QMimeData *mimeData(const QList<QTreeWidgetItem *> &items) const override;
};

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    void addFiles(const QStringList &paths);

protected:
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dragLeaveEvent(QDragLeaveEvent *event) override;
    void dropEvent(QDropEvent *event) override;
    void closeEvent(QCloseEvent *event) override;

private:
    void browse();
    void startNext();
    void onFinished(Encoder::Outcome outcome, const QString &path, const QString &message);
    void copySelected();
    void showInFolder();
    void removeSelected();
    void updateActions();
    qint64 limitBytes() const;
    QStringList selectedOutputs() const;

    DropZone *m_dropZone;
    QComboBox *m_preset;
    QDoubleSpinBox *m_custom;
    JobList *m_list;
    QProgressBar *m_progress;
    QLabel *m_hint;
    QPushButton *m_copy;
    QPushButton *m_folder;
    QPushButton *m_remove;
    QPushButton *m_cancel;
    Encoder *m_encoder;
    QTreeWidgetItem *m_current = nullptr;
};
