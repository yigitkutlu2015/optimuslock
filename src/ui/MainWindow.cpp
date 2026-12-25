#include "MainWindow.h"

#include "core/Agent.h"
#include "stream/ScreenStreamer.h"
#include "ui/BlockListDialog.h"
#include "ui/DeviceCard.h"
#include "ui/ControlDialog.h"
#include "ui/ScreenViewerDialog.h"
#include "ui/SettingsDialog.h"

#include <QAction>
#include <QFileDialog>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QIcon>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPixmap>
#include <QProgressDialog>
#include <QResizeEvent>
#include <QScrollArea>
#include <QSet>
#include <QSplitter>
#include <QStackedWidget>
#include <QStyle>
#include <QTableWidget>
#include <QToolBar>
#include <QToolButton>
#include <QVBoxLayout>
#include <QDebug>

MainWindow::MainWindow(Agent* agent, QWidget* parent)
    : QWidget(parent)
    , m_agent(agent)
{
    setWindowTitle(QStringLiteral("OptimusLock — Bilgisayar İzleme"));
    setWindowIcon(QIcon(QStringLiteral(":/icons/optimuslock.png")));
    setMinimumSize(1040, 660);
    buildUi();

    connect(m_agent, &Agent::devicesUpdated, this, &MainWindow::onDevicesUpdated);
    connect(m_agent, &Agent::commandLogUpdated, this, &MainWindow::onCommandLogUpdated);
    connect(m_agent, &Agent::cloudError, this, [this](const QString& err) {
        m_statusLabel->setText(QStringLiteral("Bağlantı hatası: %1").arg(err));
    });
    connect(m_agent, &Agent::notification, this,
            [this](const QString&, const QString& msg) { m_statusLabel->setText(msg); });

    refreshNow();
}

void MainWindow::buildUi()
{
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(12, 12, 12, 12);
    root->setSpacing(8);

    // Üst başlık
    auto* header = new QHBoxLayout;
    auto* logo = new QLabel(this);
    const QPixmap px(QStringLiteral(":/icons/optimuslock.png"));
    if (!px.isNull())
        logo->setPixmap(px.scaled(36, 36, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    auto* title = new QLabel(QStringLiteral("OptimusLock"), this);
    QFont tf = title->font();
    tf.setPointSize(tf.pointSize() + 4);
    tf.setBold(true);
    title->setFont(tf);
    auto* subtitle = new QLabel(QStringLiteral("Bilgisayar İzleme"), this);
    subtitle->setObjectName(QStringLiteral("SubtitleLabel"));
    m_summaryLabel = new QLabel(this);
    m_summaryLabel->setObjectName(QStringLiteral("SummaryLabel"));
    header->addWidget(logo);
    header->addWidget(title);
    header->addWidget(subtitle);
    header->addStretch(1);
    header->addWidget(m_summaryLabel);
    root->addLayout(header);

    // Araç çubuğu (Veyon tarzı: üstte özellik düğmeleri)
    buildToolbar(root);

    // Görünüm seçici + arama (Veyon tarzı: arama kutusu görünümün üstünde)
    buildDeviceViews(root);

    // Alt: komut logu
    auto* splitter = new QSplitter(Qt::Vertical, this);

    auto* logGroup = new QGroupBox(QStringLiteral("Son Komutlar"), splitter);
    auto* lgLayout = new QVBoxLayout(logGroup);
    m_logTable = new QTableWidget(logGroup);
    m_logTable->setColumnCount(5);
    m_logTable->setHorizontalHeaderLabels({
        QStringLiteral("Zaman"),
        QStringLiteral("Hedef"),
        QStringLiteral("Komut"),
        QStringLiteral("Durum"),
        QStringLiteral("Hata"),
    });
    m_logTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_logTable->horizontalHeader()->setSectionResizeMode(4, QHeaderView::Stretch);
    m_logTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_logTable->setAlternatingRowColors(true);
    m_logTable->verticalHeader()->setVisible(false);
    lgLayout->addWidget(m_logTable);
    splitter->addWidget(logGroup);
    splitter->setStretchFactor(0, 1);
    root->addWidget(splitter, 1);

    // Alt durum çubuğu (Veyon tarzı)
    auto* statusRow = new QHBoxLayout;
    m_statusLabel = new QLabel(QStringLiteral("Hazır."), this);
    statusRow->addWidget(m_statusLabel, 1);
    root->addLayout(statusRow);

    connect(m_deviceTable, &QTableWidget::itemSelectionChanged, this,
            &MainWindow::onSelectionChanged);
    connect(m_deviceTable, &QTableWidget::cellDoubleClicked, this,
            &MainWindow::openLiveViewForRow);
    connect(m_filterEdit, &QLineEdit::textChanged, this, &MainWindow::applyFilter);
}

void MainWindow::buildToolbar(QVBoxLayout* root)
{
    m_toolbar = new QToolBar(this);
    m_toolbar->setIconSize(QSize(18, 18));
    m_toolbar->setMovable(false);
    m_toolbar->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);

    auto* refreshAction = m_toolbar->addAction(
        style()->standardIcon(QStyle::SP_BrowserReload), QStringLiteral("Yenile"));
    connect(refreshAction, &QAction::triggered, this, &MainWindow::refreshNow);
    m_toolbar->addSeparator();

    m_lockAction = m_toolbar->addAction(
        style()->standardIcon(QStyle::SP_DialogDiscardButton),
        QStringLiteral("Ekranı Kilitle"));
    connect(m_lockAction, &QAction::triggered, this, [this]() {
        bool ok = false;
        const QString target = resolveTarget(&ok);
        if (!ok)
            return;
        if (QMessageBox::question(this, QStringLiteral("Ekran Kilidi"),
                                  QStringLiteral("%1 ekranı kilitlensin mi?")
                                      .arg(targetDescription(target)))
            != QMessageBox::Yes)
            return;
        sendCommandTo(target, QStringLiteral("lock"),
                      {{QStringLiteral("message"),
                        QStringLiteral("Ekran öğretmen tarafından kilitlendi.")}},
                      QStringLiteral("Kilit komutu gönderildi."));
    });

    m_unlockAction = m_toolbar->addAction(
        style()->standardIcon(QStyle::SP_DialogApplyButton),
        QStringLiteral("Kilidi Kaldır"));
    connect(m_unlockAction, &QAction::triggered, this, [this]() {
        sendToTarget(QStringLiteral("unlock"), QJsonObject{},
                     QStringLiteral("Kaldırma komutu gönderildi."));
    });
    m_toolbar->addSeparator();

    auto* webAction = m_toolbar->addAction(
        style()->standardIcon(QStyle::SP_DriveNetIcon), QStringLiteral("Web Engelleme..."));
    connect(webAction, &QAction::triggered, this, [this]() {
        BlockListDialog dlg(QStringLiteral("web"), m_agent, this);
        dlg.exec();
    });
    auto* appAction = m_toolbar->addAction(
        style()->standardIcon(QStyle::SP_ComputerIcon),
        QStringLiteral("Uygulama Engelleme..."));
    connect(appAction, &QAction::triggered, this, [this]() {
        BlockListDialog dlg(QStringLiteral("app"), m_agent, this);
        dlg.exec();
    });

    m_guardAction = m_toolbar->addAction(
        style()->standardIcon(QStyle::SP_VistaShield),
        QStringLiteral("Görev Yöneticisi Engeli"));
    m_guardAction->setCheckable(true);
    connect(m_guardAction, &QAction::toggled, this, [this](bool on) {
        if (m_updatingUi)
            return;
        QJsonObject payload;
        payload.insert(QStringLiteral("enabled"), on);
        sendToTarget(QStringLiteral("taskguard"), payload,
                     on ? QStringLiteral("Görev yöneticisi engeli açıldı.")
                        : QStringLiteral("Görev yöneticisi engeli kapatıldı."));
    });
    m_toolbar->addSeparator();

    auto* fileAction = m_toolbar->addAction(
        style()->standardIcon(QStyle::SP_DialogSaveButton),
        QStringLiteral("Dosya Gönder..."));
    connect(fileAction, &QAction::triggered, this, &MainWindow::sendFileToTarget);
    m_toolbar->addSeparator();

    auto* viewAction = m_toolbar->addAction(
        style()->standardIcon(QStyle::SP_MediaPlay), QStringLiteral("Canlı İzle"));
    connect(viewAction, &QAction::triggered, this, &MainWindow::openLiveView);

    auto* controlAction = m_toolbar->addAction(
        style()->standardIcon(QStyle::SP_DesktopIcon),
        QStringLiteral("İzleme ve Kontrol"));
    controlAction->setToolTip(
        QStringLiteral("Seçili bilgisayarın ekranını canlı izleyin; isterseniz "
                       "fare ve klavye ile uzaktan kontrol edin."));
    connect(controlAction, &QAction::triggered, this, &MainWindow::openControl);

    auto* settingsAction = m_toolbar->addAction(
        style()->standardIcon(QStyle::SP_FileDialogDetailedView),
        QStringLiteral("Ayarlar..."));
    connect(settingsAction, &QAction::triggered, this, [this]() {
        SettingsDialog dlg(m_agent, this);
        dlg.exec();
    });

    root->addWidget(m_toolbar);
}

void MainWindow::buildDeviceViews(QVBoxLayout* root)
{
    // Görünüm seçici satırı: solda Monitör/Liste düğmeleri, sağda arama kutusu
    auto* viewRow = new QHBoxLayout;

    m_monitorBtn = new QToolButton(this);
    m_monitorBtn->setText(QStringLiteral("Monitör"));
    m_monitorBtn->setCheckable(true);
    m_monitorBtn->setChecked(true);
    m_monitorBtn->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_monitorBtn->setIcon(style()->standardIcon(QStyle::SP_TitleBarMaxButton));

    m_listBtn = new QToolButton(this);
    m_listBtn->setText(QStringLiteral("Liste"));
    m_listBtn->setCheckable(true);
    m_listBtn->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_listBtn->setIcon(style()->standardIcon(QStyle::SP_FileDialogListView));

    // QToolButton QAction olmadığı için grup yerine karşılıklı kilitleme
    connect(m_monitorBtn, &QToolButton::toggled, this, [this](bool on) {
        if (on) {
            m_listBtn->setChecked(false);
            setMonitorView(true);
        }
    });
    connect(m_listBtn, &QToolButton::toggled, this, [this](bool on) {
        if (on) {
            m_monitorBtn->setChecked(false);
            setMonitorView(false);
        }
    });

    viewRow->addWidget(m_monitorBtn);
    viewRow->addWidget(m_listBtn);
    viewRow->addStretch(1);

    auto* searchIcon = new QLabel(this);
    searchIcon->setPixmap(style()->standardIcon(QStyle::SP_FileDialogContentsView)
                              .pixmap(16, 16));
    viewRow->addWidget(searchIcon);
    m_filterEdit = new QLineEdit(this);
    m_filterEdit->setPlaceholderText(QStringLiteral("Bilgisayar ara..."));
    m_filterEdit->setClearButtonEnabled(true);
    m_filterEdit->setMaximumWidth(260);
    viewRow->addWidget(m_filterEdit);

    root->addLayout(viewRow);

    // Yığılmış cihaz görünümleri
    m_viewStack = new QStackedWidget(this);
    buildMonitorView();

    // Liste görünümü (tablo)
    auto* deviceGroup = new QGroupBox(QStringLiteral("Sınıf Bilgisayarları"), this);
    auto* dgLayout = new QVBoxLayout(deviceGroup);
    m_deviceTable = new QTableWidget(deviceGroup);
    m_deviceTable->setColumnCount(10);
    m_deviceTable->setHorizontalHeaderLabels({
        QStringLiteral("Bilgisayar"),
        QStringLiteral("Rol"),
        QStringLiteral("İşletim Sistemi"),
        QStringLiteral("Durum"),
        QStringLiteral("Son Sinyal"),
        QStringLiteral("IP"),
        QStringLiteral("Görev Yöneticisi"),
        QStringLiteral("Ekran Kilidi"),
        QStringLiteral("Web Engeli"),
        QStringLiteral("Uygulama Engeli"),
    });
    m_deviceTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_deviceTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_deviceTable->setSelectionMode(QAbstractItemView::SingleSelection);
    m_deviceTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_deviceTable->setAlternatingRowColors(true);
    m_deviceTable->verticalHeader()->setVisible(false);
    dgLayout->addWidget(m_deviceTable);
    m_viewStack->addWidget(deviceGroup);

    root->addWidget(m_viewStack, 1);
}

void MainWindow::buildMonitorView()
{
    m_monitorScroll = new QScrollArea(this);
    m_monitorScroll->setWidgetResizable(true);
    m_monitorScroll->setFrameShape(QFrame::NoFrame);
    m_monitorScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

    m_monitorHost = new QWidget(m_monitorScroll);
    m_monitorGrid = new QGridLayout(m_monitorHost);
    m_monitorGrid->setContentsMargins(4, 4, 4, 4);
    m_monitorGrid->setHorizontalSpacing(12);
    m_monitorGrid->setVerticalSpacing(12);
    m_monitorGrid->setAlignment(Qt::AlignTop | Qt::AlignLeft);

    m_monitorScroll->setWidget(m_monitorHost);
    m_viewStack->addWidget(m_monitorScroll);
}

void MainWindow::setMonitorView(bool monitor)
{
    // buildDeviceViews sırası: 0 = monitör (scroll), 1 = liste (tablo grubu)
    m_viewStack->setCurrentIndex(monitor ? 0 : 1);
    if (monitor)
        relayoutCards();
}

bool MainWindow::rowMatchesFilter(int row) const
{
    if (m_filter.isEmpty())
        return true;
    for (int c = 0; c < m_deviceTable->columnCount(); ++c) {
        QTableWidgetItem* it = m_deviceTable->item(row, c);
        if (it && it->text().contains(m_filter, Qt::CaseInsensitive))
            return true;
    }
    return false;
}

void MainWindow::applyFilter()
{
    m_filter = m_filterEdit->text().trimmed();

    // Filtre uygula
    for (int r = 0; r < m_deviceTable->rowCount(); ++r)
        m_deviceTable->setRowHidden(r, !rowMatchesFilter(r));

    // Monitör görünümü: kartlar relayoutCards içinde filtrelenir
    relayoutCards();
}

void MainWindow::rebuildCards()
{
    // Mevcut kartları cihaz listesiyle eşleştir: yeniden kullan, eskisini sil,
    // yenisini ekle.
    QHash<QString, DeviceCard*> existing;
    for (DeviceCard* card : m_cards)
        existing.insert(card->deviceId(), card);

    QList<DeviceCard*> fresh;
    for (const Device& d : m_devices) {
        if (DeviceCard* oldCard = existing.take(d.id)) {
            oldCard->setDevice(d);
        } else {
            auto* card = new DeviceCard(d, m_monitorHost);
            connect(card, &DeviceCard::selected, this, [this](const QString& id) {
                const int row = m_rowById.value(id, -1);
                if (row >= 0)
                    m_deviceTable->selectRow(row);
            });
            connect(card, &DeviceCard::activated, this, [this](const QString& id) {
                for (const Device& d : m_devices) {
                    if (d.id == id) {
                        showLiveView(d);
                        break;
                    }
                }
            });
            fresh.append(card);
        }
    }

    // Artan kalanlar (silinen cihazlar) kaldırılır
    for (DeviceCard* card : existing.values()) {
        m_cards.removeAll(card);
        card->deleteLater();
    }

    for (DeviceCard* card : fresh)
        m_cards.append(card);

    relayoutCards();
}

void MainWindow::relayoutCards()
{
    if (!m_monitorGrid)
        return;

    // Filtre uygula
    QList<DeviceCard*> visible;
    for (DeviceCard* card : m_cards) {
        const bool match = m_filter.isEmpty() || [&] {
            for (const Device& d : m_devices) {
                if (d.id == card->deviceId())
                    return d.name.contains(m_filter, Qt::CaseInsensitive)
                           || d.ip.contains(m_filter, Qt::CaseInsensitive)
                           || d.roleTr().contains(m_filter, Qt::CaseInsensitive);
            }
            return true;
        }();
        card->setVisible(match);
        if (match)
            visible.append(card);
    }

    // Kartları sıfırla ve genişliğe göre sütun sayısını hesapla
    while (m_monitorGrid->count() > 0) {
        QLayoutItem* item = m_monitorGrid->takeAt(0);
        if (item->widget())
            item->widget()->setParent(m_monitorHost);
        delete item;
    }

    const int cardWidth = 216 + 12; // kart + yatay boşluk
    const int avail = m_monitorHost->width() > 0 ? m_monitorHost->width() : width();
    const int cols = qMax(1, (avail - 16) / cardWidth);

    for (int i = 0; i < visible.size(); ++i)
        m_monitorGrid->addWidget(visible.at(i), i / cols, i % cols, 1, 1,
                                 Qt::AlignTop | Qt::AlignLeft);

    m_monitorHost->updateGeometry();
}

void MainWindow::syncCardSelection(const QString& selectedId)
{
    for (DeviceCard* card : m_cards)
        card->setSelected(card->deviceId() == selectedId);
}

void MainWindow::updateSummary(const QList<Device>& devices)
{
    int online = 0;
    for (const Device& d : devices)
        if (d.isOnline())
            ++online;
    m_summaryLabel->setText(QStringLiteral("%1 bilgisayar · %2 çevrimiçi")
                                .arg(devices.size())
                                .arg(online));
}

void MainWindow::refreshNow()
{
    if (m_agent)
        m_agent->refreshTeacherData();
}

void MainWindow::resizeEvent(QResizeEvent* e)
{
    QWidget::resizeEvent(e);
    if (m_viewStack && m_viewStack->currentIndex() == 0)
        relayoutCards();
}

QString MainWindow::resolveTarget(bool* ok)
{
    *ok = true;
    const auto items = m_deviceTable->selectedItems();
    if (!items.isEmpty()) {
        const int row = items.first()->row();
        QTableWidgetItem* idItem = m_deviceTable->item(row, 0);
        if (idItem)
            return idItem->data(Qt::UserRole).toString();
    }
    const auto ret = QMessageBox::question(
        this, QStringLiteral("Hedef Seçimi"),
        QStringLiteral("Seçili bilgisayar yok. Komut tüm bilgisayarlara gönderilsin mi?"),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (ret != QMessageBox::Yes) {
        *ok = false;
        return {};
    }
    return {}; // broadcast
}

QString MainWindow::targetDescription(const QString& target)
{
    if (target.isEmpty())
        return QStringLiteral("Tüm bilgisayarların");
    for (const Device& d : m_devices) {
        if (d.id == target)
            return QStringLiteral("'%1' bilgisayarının").arg(d.name);
    }
    return QStringLiteral("Seçili bilgisayarın");
}

void MainWindow::sendCommandTo(const QString& target, const QString& type,
                               const QJsonObject& payload, const QString& successText)
{
    m_agent->sendCommand(target, type, payload,
                         [this, successText](bool sent, const QJsonDocument&,
                                             const QString& err) {
                             if (sent) {
                                 m_statusLabel->setText(successText);
                                 refreshNow();
                             } else {
                                 m_statusLabel->setText(
                                     QStringLiteral("Komut gönderilemedi: %1").arg(err));
                                 QMessageBox::warning(this, QStringLiteral("Hata"),
                                                      QStringLiteral("Komut gönderilemedi:\n%1")
                                                          .arg(err));
                             }
                         });
}

void MainWindow::sendToTarget(const QString& type, const QJsonObject& payload,
                              const QString& successText)
{
    bool ok = false;
    const QString target = resolveTarget(&ok);
    if (!ok)
        return;
    sendCommandTo(target, type, payload, successText);
}

void MainWindow::sendFileToTarget()
{
    bool ok = false;
    const QString target = resolveTarget(&ok);
    if (!ok)
        return;

    const QString path = QFileDialog::getOpenFileName(this, QStringLiteral("Gönderilecek dosyayı seçin"));
    if (path.isEmpty())
        return;

    auto* progress = new QProgressDialog(QStringLiteral("Dosya yükleniyor..."), QString(), 0, 0,
                                         this);
    progress->setWindowModality(Qt::WindowModal);
    progress->setCancelButton(nullptr);
    progress->show();

    m_agent->sendFile(path, target,
                      [this, progress](bool sent, const QJsonDocument&, const QString& err) {
                          progress->hide();
                          progress->deleteLater();
                          if (sent) {
                              m_statusLabel->setText(QStringLiteral("Dosya gönderildi."));
                              refreshNow();
                          } else {
                              m_statusLabel->setText(
                                  QStringLiteral("Dosya gönderilemedi: %1").arg(err));
                              QMessageBox::warning(this, QStringLiteral("Hata"),
                                                   QStringLiteral("Dosya gönderilemedi:\n%1")
                                                       .arg(err));
                          }
                      });
}

void MainWindow::onSelectionChanged()
{
    const auto items = m_deviceTable->selectedItems();
    m_updatingUi = true;
    QString selectedId;
    if (items.size() == m_deviceTable->columnCount()) {
        const int row = items.first()->row();
        if (row >= 0 && row < m_devices.size()) {
            m_guardAction->setChecked(m_devices.at(row).taskGuard);
            selectedId = m_devices.at(row).id;
        }
    }
    m_updatingUi = false;
    syncCardSelection(selectedId);
}

void MainWindow::openLiveView()
{
    const auto items = m_deviceTable->selectedItems();
    if (items.isEmpty()) {
        QMessageBox::information(this, QStringLiteral("Canlı İzleme"),
                                 QStringLiteral("Canlı izlemek için listeden bir bilgisayar "
                                                "seçin (veya satıra çift tıklayın)."));
        return;
    }
    const int row = items.first()->row();
    if (row < 0 || row >= m_devices.size())
        return;
    showLiveView(m_devices.at(row));
}

void MainWindow::openLiveViewForRow(int row, int column)
{
    Q_UNUSED(column)
    if (row < 0 || row >= m_devices.size())
        return;
    showLiveView(m_devices.at(row));
}

void MainWindow::showLiveView(const Device& device)
{
    if (!device.isOnline()) {
        QMessageBox::warning(this, QStringLiteral("Canlı İzleme"),
                             QStringLiteral("'%1' bilgisayarı çevrimdışı görünüyor.")
                                 .arg(device.name));
        return;
    }
    if (device.ip.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("Canlı İzleme"),
                             QStringLiteral("'%1' için IP adresi bilinmiyor. Birkaç saniye "
                                            "bekleyip yenileyin.")
                                 .arg(device.name));
        return;
    }
    auto* dlg = new ScreenViewerDialog(device, m_agent, this);
    dlg->setAttribute(Qt::WA_DeleteOnClose);
    dlg->show();
    dlg->raise();
    dlg->activateWindow();
    m_statusLabel->setText(
        QStringLiteral("Canlı izleme başladı: %1 (%2)").arg(device.name, device.ip));
}

void MainWindow::openControl()
{
    const auto items = m_deviceTable->selectedItems();
    if (items.isEmpty()) {
        QMessageBox::information(this, QStringLiteral("İzleme ve Kontrol"),
                                 QStringLiteral("İzlemek/kontrol etmek için listeden bir "
                                                "bilgisayar seçin."));
        return;
    }
    const int row = items.first()->row();
    if (row < 0 || row >= m_devices.size())
        return;
    showControl(m_devices.at(row));
}

void MainWindow::showControl(const Device& device)
{
    if (!device.isOnline()) {
        QMessageBox::warning(this, QStringLiteral("İzleme ve Kontrol"),
                             QStringLiteral("'%1' bilgisayarı çevrimdışı görünüyor.")
                                 .arg(device.name));
        return;
    }
    if (device.ip.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("İzleme ve Kontrol"),
                             QStringLiteral("'%1' için IP adresi bilinmiyor. Birkaç saniye "
                                            "bekleyip yenileyin.")
                                 .arg(device.name));
        return;
    }
    auto* dlg = new ControlDialog(device, m_agent, this);
    dlg->setAttribute(Qt::WA_DeleteOnClose);
    dlg->show();
    dlg->raise();
    dlg->activateWindow();
    m_statusLabel->setText(
        QStringLiteral("İzleme ve kontrol başladı: %1 (%2)").arg(device.name, device.ip));
}

void MainWindow::onDevicesUpdated(const QList<Device>& devices)
{
    m_devices = devices;

    QString selectedId;
    const auto sel = m_deviceTable->selectedItems();
    if (!sel.isEmpty()) {
        QTableWidgetItem* it = m_deviceTable->item(sel.first()->row(), 0);
        if (it)
            selectedId = it->data(Qt::UserRole).toString();
    }

    m_deviceTable->setRowCount(0);
    m_deviceTable->setRowCount(devices.size());
    m_rowById.clear();
    int selectRow = -1;
    for (int i = 0; i < devices.size(); ++i) {
        const Device& d = devices.at(i);
        const bool isOnline = d.isOnline();
        m_rowById.insert(d.id, i);

        auto makeItem = [](const QString& text) { return new QTableWidgetItem(text); };

        QTableWidgetItem* nameItem = makeItem(d.name);
        nameItem->setData(Qt::UserRole, d.id);
        nameItem->setForeground(QBrush(isOnline ? QColor(QStringLiteral("#16a34a"))
                                                : QColor(QStringLiteral("#94a3b8"))));
        QFont bf = nameItem->font();
        bf.setBold(true);
        nameItem->setFont(bf);

        m_deviceTable->setItem(i, 0, nameItem);
        m_deviceTable->setItem(i, 1, makeItem(d.roleTr()));
        m_deviceTable->setItem(i, 2, makeItem(d.os));
        m_deviceTable->setItem(i, 3,
                               makeItem(isOnline ? QStringLiteral("Çevrimiçi")
                                                 : QStringLiteral("Çevrimdışı")));
        m_deviceTable->setItem(i, 4,
                               makeItem(d.lastSeen.isValid()
                                            ? d.lastSeen.toLocalTime().toString(
                                                  QStringLiteral("dd.MM.yyyy hh:mm:ss"))
                                            : QStringLiteral("-")));
        m_deviceTable->setItem(i, 5, makeItem(d.ip.isEmpty() ? QStringLiteral("-") : d.ip));
        m_deviceTable->setItem(i, 6,
                               makeItem(d.taskGuard ? QStringLiteral("Açık")
                                                    : QStringLiteral("Kapalı")));
        m_deviceTable->setItem(i, 7,
                               makeItem(d.locked ? QStringLiteral("Kilitli")
                                                 : QStringLiteral("-")));
        m_deviceTable->setItem(i, 8, makeItem(QString::number(d.webBlockCount)));
        m_deviceTable->setItem(i, 9, makeItem(QString::number(d.appBlockCount)));

        if (!selectedId.isEmpty() && d.id == selectedId)
            selectRow = i;
    }
    if (selectRow >= 0)
        m_deviceTable->selectRow(selectRow);

    // Monitör görünümü kartlarını güncelle
    rebuildCards();
    applyFilter();
    syncCardSelection(selectedId);

    updateSummary(devices);
}

void MainWindow::onCommandLogUpdated(const QList<Command>& commands)
{
    m_logTable->setRowCount(0);
    m_logTable->setRowCount(commands.size());
    for (int i = 0; i < commands.size(); ++i) {
        const Command& c = commands.at(i);
        auto makeItem = [](const QString& text) { return new QTableWidgetItem(text); };

        m_logTable->setItem(
            i, 0,
            makeItem(c.createdAt.isValid()
                         ? c.createdAt.toLocalTime().toString(QStringLiteral("dd.MM hh:mm:ss"))
                         : QStringLiteral("-")));

        QString target = QStringLiteral("Tüm bilgisayarlar");
        if (!c.deviceId.isEmpty()) {
            target = c.deviceId.left(8) + QStringLiteral("…");
            for (const Device& d : m_devices) {
                if (d.id == c.deviceId) {
                    target = d.name;
                    break;
                }
            }
        }
        m_logTable->setItem(i, 1, makeItem(target));
        m_logTable->setItem(i, 2, makeItem(c.typeTr()));

        QTableWidgetItem* statusItem = makeItem(c.statusTr());
        const QColor color =
            c.status == QLatin1String("done")
                ? QColor(QStringLiteral("#16a34a"))
                : (c.status == QLatin1String("failed") ? QColor(QStringLiteral("#dc2626"))
                                                       : QColor(QStringLiteral("#d97706")));
        statusItem->setForeground(QBrush(color));
        m_logTable->setItem(i, 3, statusItem);
        m_logTable->setItem(i, 4, makeItem(c.error));
    }
}
