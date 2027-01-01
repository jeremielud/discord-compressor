#include "mainwindow.h"
#include "dropzone.h"
#include "lang.h"

#include <QClipboard>
#include <QCloseEvent>
#include <QComboBox>
#include <QDesktopServices>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QMimeData>
#include <QProgressBar>
#include <QPushButton>
#include <QSettings>
#include <QUrl>
#include <QVBoxLayout>

namespace {

QMimeData *filesMimeData(const QStringList &paths)
{
    QList<QUrl> urls;
    for (const QString &path : paths)
        urls << QUrl::fromLocalFile(path);
    auto *mime = new QMimeData;
    mime->setUrls(urls);
    return mime;
}

QStringList localFiles(const QMimeData *mime)
{
    QStringList paths;
    const QList<QUrl> urls = mime->urls();
    for (const QUrl &url : urls) {
        if (QFileInfo(url.toLocalFile()).isFile())
            paths << url.toLocalFile();
    }
    return paths;
}

} // namespace

QMimeData *JobList::mimeData(const QList<QTreeWidgetItem *> &items) const
{
    QStringList paths;
    for (const QTreeWidgetItem *item : items) {
        const QString path = item->data(0, OutputRole).toString();
        if (!path.isEmpty())
            paths << path;
    }
    return paths.isEmpty() ? nullptr : filesMimeData(paths);
}

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    resize(640, 520);
    setAcceptDrops(true);

    auto *central = new QWidget(this);
    auto *layout = new QVBoxLayout(central);
    layout->setSpacing(10);

    auto *limitRow = new QHBoxLayout;
    auto *limitLabel = new QLabel(L("&Discord limit:", "&Limite Discord :"));
    m_preset = new QComboBox;
    m_preset->addItem(L("20 MB: free account", "20 Mo : compte gratuit"), 20);
    m_preset->addItem(L("50 MB: Nitro Basic or level 2 server", "50 Mo : Nitro Basic ou serveur niveau 2"), 50);
    m_preset->addItem(L("100 MB: level 3 server", "100 Mo : serveur niveau 3"), 100);
    m_preset->addItem(L("500 MB: Nitro", "500 Mo : Nitro"), 500);
    m_preset->addItem(L("Other size", "Autre taille"), 0);
    limitLabel->setBuddy(m_preset);
    m_custom = new QDoubleSpinBox;
    m_custom->setRange(1, 4000);
    m_custom->setDecimals(1);
    m_custom->setSuffix(L(" MB", " Mo"));
    m_custom->setAccessibleName(L("Other size", "Autre taille"));
    limitRow->addWidget(limitLabel);
    limitRow->addWidget(m_preset);
    limitRow->addWidget(m_custom);
    limitRow->addStretch();
    layout->addLayout(limitRow);

    m_dropZone = new DropZone;
    layout->addWidget(m_dropZone);

    m_list = new JobList;
    m_list->setHeaderLabels({L("Video", "Vidéo"), L("Before", "Avant"), L("After", "Après"), L("Status", "État")});
    m_list->setRootIsDecorated(false);
    m_list->setAlternatingRowColors(true);
    m_list->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_list->setDragDropMode(QAbstractItemView::DragOnly);
    m_list->setTextElideMode(Qt::ElideMiddle);
    m_list->header()->setStretchLastSection(false);
    m_list->header()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_list->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    layout->addWidget(m_list, 1);

    m_progress = new QProgressBar;
    m_cancel = new QPushButton(L("C&ancel", "&Annuler"));
    auto *progressRow = new QHBoxLayout;
    progressRow->addWidget(m_progress, 1);
    progressRow->addWidget(m_cancel);
    layout->addLayout(progressRow);

    m_hint = new QLabel(L("Drag a finished video into Discord, or copy it and paste it there.",
                          "Glisse une vidéo terminée dans Discord, ou copie-la puis colle-la."));
    m_hint->setWordWrap(true);
    m_hint->setVisible(false);
    layout->addWidget(m_hint);

    auto *buttons = new QHBoxLayout;
    m_copy = new QPushButton(QIcon::fromTheme("edit-copy"), L("&Copy file", "&Copier le fichier"));
    m_folder = new QPushButton(QIcon::fromTheme("folder-open"), L("&Show in folder", "&Ouvrir le dossier"));
    m_remove = new QPushButton(L("&Remove from list", "&Retirer de la liste"));
    buttons->addWidget(m_copy);
    buttons->addWidget(m_folder);
    buttons->addStretch();
    buttons->addWidget(m_remove);
    layout->addLayout(buttons);
    setCentralWidget(central);

    QSettings settings;
    const double limit = settings.value("limitMB", 20).toDouble();
    const int known = m_preset->findData(static_cast<int>(limit));
    const bool preset = known >= 0 && limit == static_cast<int>(limit) && limit > 0;
    m_preset->setCurrentIndex(preset ? known : m_preset->count() - 1);
    m_custom->setValue(preset ? 10 : limit);
    const auto limitChanged = [this] {
        m_custom->setVisible(m_preset->currentData().toInt() == 0);
        QSettings().setValue("limitMB", limitBytes() / 1e6);
    };
    m_custom->setVisible(!preset);
    connect(m_preset, &QComboBox::currentIndexChanged, this, limitChanged);
    connect(m_custom, &QDoubleSpinBox::valueChanged, this, limitChanged);

    m_encoder = new Encoder(this);
    connect(m_encoder, &Encoder::progress, m_progress, &QProgressBar::setValue);
    connect(m_encoder, &Encoder::planned, this, [this](const QString &summary) {
        m_current->setText(3, L("Compressing: ", "Compression : ") + summary);
    });
    connect(m_encoder, &Encoder::finished, this, &MainWindow::onFinished);

    connect(m_dropZone, &QAbstractButton::clicked, this, &MainWindow::browse);
    connect(m_copy, &QPushButton::clicked, this, &MainWindow::copySelected);
    connect(m_folder, &QPushButton::clicked, this, &MainWindow::showInFolder);
    connect(m_cancel, &QPushButton::clicked, m_encoder, &Encoder::cancel);
    connect(m_remove, &QPushButton::clicked, this, &MainWindow::removeSelected);
    connect(m_list, &QTreeWidget::itemSelectionChanged, this, &MainWindow::updateActions);
    connect(m_list, &QTreeWidget::itemDoubleClicked, this, [](QTreeWidgetItem *item) {
        const QString path = item->data(0, JobList::OutputRole).toString();
        if (!path.isEmpty())
            QDesktopServices::openUrl(QUrl::fromLocalFile(path));
    });
    updateActions();
}

qint64 MainWindow::limitBytes() const
{
    const int preset = m_preset->currentData().toInt();
    return qRound64((preset ? preset : m_custom->value()) * 1e6);
}

void MainWindow::browse()
{
    QSettings settings;
    const QStringList paths = QFileDialog::getOpenFileNames(
        this, L("Choose videos", "Choisir des vidéos"),
        settings.value("folder", QDir::homePath()).toString(),
        L("Videos", "Vidéos") + " (*.mp4 *.mkv *.avi *.mov *.webm *.m4v *.mts *.m2ts *.ts *.wmv *.flv *.mpg *.mpeg *.ogv *.3gp);;"
            + L("All files", "Tous les fichiers") + " (*)");
    if (paths.isEmpty())
        return;
    settings.setValue("folder", QFileInfo(paths.first()).absolutePath());
    addFiles(paths);
}

void MainWindow::addFiles(const QStringList &paths)
{
    for (const QString &path : paths) {
        const QFileInfo info(path);
        auto *item = new QTreeWidgetItem(m_list);
        item->setText(0, info.fileName());
        item->setToolTip(0, info.absoluteFilePath());
        item->setText(1, megabytes(info.size()));
        item->setText(3, L("Waiting", "En attente"));
        item->setData(0, JobList::InputRole, info.absoluteFilePath());
        item->setData(0, JobList::LimitRole, limitBytes());
        item->setData(0, JobList::StateRole, JobList::Waiting);
    }
    startNext();
}

void MainWindow::startNext()
{
    if (m_current)
        return;
    for (int i = 0; i < m_list->topLevelItemCount(); ++i) {
        QTreeWidgetItem *item = m_list->topLevelItem(i);
        if (item->data(0, JobList::StateRole).toInt() != JobList::Waiting)
            continue;
        m_current = item;
        item->setData(0, JobList::StateRole, JobList::Running);
        item->setText(3, L("Reading", "Lecture"));
        m_progress->setValue(0);
        updateActions();
        m_encoder->start(item->data(0, JobList::InputRole).toString(), item->data(0, JobList::LimitRole).toLongLong());
        return;
    }
    updateActions();
}

void MainWindow::onFinished(Encoder::Outcome outcome, const QString &path, const QString &message)
{
    QTreeWidgetItem *item = m_current;
    m_current = nullptr;
    const bool ok = outcome == Encoder::Done || outcome == Encoder::AlreadyFits;
    item->setData(0, JobList::StateRole, ok ? JobList::Ready : JobList::Error);
    if (ok) {
        item->setData(0, JobList::OutputRole, path);
        item->setText(2, megabytes(QFileInfo(path).size()));
        item->setText(3, outcome == Encoder::Done ? L("Ready", "Prête") : L("Already fits", "Tient déjà"));
        item->setToolTip(3, path);
        m_hint->setVisible(true);
        if (m_list->selectedItems().isEmpty())
            item->setSelected(true);
    } else {
        // ffmpeg messages can be long: one line in the list, everything in the tooltip.
        item->setText(3, outcome == Encoder::Cancelled ? L("Cancelled", "Annulée")
                                                       : message.section('\n', -1).left(60));
        item->setToolTip(3, message);
    }
    // Queued: the encoder reports some failures before start() has returned.
    QMetaObject::invokeMethod(this, &MainWindow::startNext, Qt::QueuedConnection);
    updateActions();
}

QStringList MainWindow::selectedOutputs() const
{
    QStringList paths;
    const QList<QTreeWidgetItem *> items = m_list->selectedItems();
    for (const QTreeWidgetItem *item : items) {
        const QString path = item->data(0, JobList::OutputRole).toString();
        if (!path.isEmpty())
            paths << path;
    }
    return paths;
}

void MainWindow::copySelected()
{
    QGuiApplication::clipboard()->setMimeData(filesMimeData(selectedOutputs()));
}

void MainWindow::showInFolder()
{
    QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(selectedOutputs().first()).absolutePath()));
}

// Removes the selection from the list, never from the disk. The video being compressed stays.
void MainWindow::removeSelected()
{
    const QList<QTreeWidgetItem *> items = m_list->selectedItems();
    for (QTreeWidgetItem *item : items) {
        if (item != m_current)
            delete item;
    }
    updateActions();
}

void MainWindow::updateActions()
{
    const QList<QTreeWidgetItem *> items = m_list->selectedItems();
    const bool hasOutput = !selectedOutputs().isEmpty();
    m_copy->setEnabled(hasOutput);
    m_folder->setEnabled(hasOutput);
    m_remove->setEnabled(items.size() > (items.contains(m_current) ? 1 : 0));
    m_progress->setVisible(m_current);
    m_cancel->setVisible(m_current);
}

void MainWindow::dragEnterEvent(QDragEnterEvent *event)
{
    if (event->source() != m_list && !localFiles(event->mimeData()).isEmpty()) {
        event->acceptProposedAction();
        m_dropZone->setHighlighted(true);
    }
}

void MainWindow::dragLeaveEvent(QDragLeaveEvent *)
{
    m_dropZone->setHighlighted(false);
}

void MainWindow::dropEvent(QDropEvent *event)
{
    m_dropZone->setHighlighted(false);
    event->acceptProposedAction();
    addFiles(localFiles(event->mimeData()));
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    if (m_current
        && QMessageBox::question(this, windowTitle(),
                                 L("A video is being compressed. Quit anyway?",
                                   "Une vidéo est en cours de compression. Quitter quand même ?"))
            != QMessageBox::Yes)
        event->ignore();
}
