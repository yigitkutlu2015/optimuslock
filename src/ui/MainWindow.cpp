#include "MainWindow.h"

#include "core/Agent.h"
#include "platform/Platform.h"
#include "stream/ScreenStreamer.h"
#include "ui/BlockListDialog.h"
#include "ui/DeviceCard.h"
#include "ui/ControlDialog.h"
#include "ui/ScreenViewerDialog.h"
#include "ui/SettingsDialog.h"

#include <QAction>
#include <QButtonGroup>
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
#include <QPushButton>
#include <QResizeEvent>
#include <QScrollArea>
#include <QSet>
#include <QSplitter>
#include <QStackedWidget>
#include <QStyle>
#include <QTableWidget>
#include <QTextEdit>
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
    connect(m_agent, &Agent::connectionChanged, this, [this](bool ok) {
        if (!m_connLabel)
            return;
        m_connLabel->setText(ok ? QStringLiteral("● Bağlı")
                                : QStringLiteral("● Çevrimdışı"));
        m_connLabel->setStyleSheet(ok ? QStringLiteral("color:#22C55E; font-size:12px;")
                                      : QStringLiteral("color:#EF4444; font-size:12px;"));
    });
    connect(m_agent, &Agent::notification, this,
            [this](const QString&, const QString& msg) { m_statusLabel->setText(msg); });

    refreshNow();
}

void MainWindow::buildUi()
{
    // Ana düzen: solda gezinme menüsü, sağda sayfalar, altta durum çubuğu
    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);

    auto* body = new QHBoxLayout;
    body->setContentsMargins(0, 0, 0, 0);
    body->setSpacing(0);
    outer->addLayout(body, 1);

    buildSidebar(body);

    m_pages = new QStackedWidget(this);
    body->addWidget(m_pages, 1);

    // --- Sayfa 0: Cihazlar (izleme + komut günlüğü) ---
    auto* home = new QWidget(this);
    auto* root = new QVBoxLayout(home);
    root->setContentsMargins(14, 12, 14, 10);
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

    m_pages->addWidget(home);

    // --- Diğer sayfalar ---
    m_pages->addWidget(buildPowerPage());
    m_pages->addWidget(buildSoundPage());
    m_pages->addWidget(buildGuardPage());
    m_pages->addWidget(buildScreenPage());
    m_pages->addWidget(buildLogPage());

    // Alt durum çubuğu (tüm sayfalarda görünür)
    auto* statusRow = new QHBoxLayout;
    statusRow->setContentsMargins(14, 4, 14, 8);
    m_statusLabel = new QLabel(QStringLiteral("Hazır."), this);
    statusRow->addWidget(m_statusLabel, 1);
    outer->addLayout(statusRow);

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
        if (m_guardPageBtn)
            m_guardPageBtn->setChecked(on);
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

    if (m_guardPageBtn)
        m_guardPageBtn->setChecked(m_guardAction && m_guardAction->isChecked());
    const QString targetText = currentTargetText();
    for (QLabel* l : m_targetLabels)
        l->setText(targetText);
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
    fillLogTable(m_logTable, commands);
    fillLogTable(m_allLogTable, commands);
}

void MainWindow::fillLogTable(QTableWidget* table, const QList<Command>& commands)
{
    if (!table)
        return;
    table->setRowCount(0);
    table->setRowCount(commands.size());
    for (int i = 0; i < commands.size(); ++i) {
        const Command& c = commands.at(i);
        auto makeItem = [](const QString& text) { return new QTableWidgetItem(text); };

        table->setItem(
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
        table->setItem(i, 1, makeItem(target));
        table->setItem(i, 2, makeItem(c.typeTr()));

        QTableWidgetItem* statusItem = makeItem(c.statusTr());
        const QColor color =
            c.status == QLatin1String("done")
                ? QColor(QStringLiteral("#16a34a"))
                : (c.status == QLatin1String("failed") ? QColor(QStringLiteral("#dc2626"))
                                                       : QColor(QStringLiteral("#d97706")));
        statusItem->setForeground(QBrush(color));
        table->setItem(i, 3, statusItem);
        table->setItem(i, 4, makeItem(c.error));
    }
}

// -------------------------------------------------------------------- yardımcı

namespace {

QLabel* pageTitle(const QString& text, QWidget* parent)
{
    auto* l = new QLabel(text, parent);
    QFont f = l->font();
    f.setPointSize(f.pointSize() + 7);
    f.setBold(true);
    l->setFont(f);
    l->setStyleSheet(QStringLiteral("color:#0F172A;"));
    return l;
}

QPushButton* bigButton(const QString& text, const QString& bg, QWidget* parent)
{
    auto* b = new QPushButton(text, parent);
    b->setMinimumHeight(56);
    b->setStyleSheet(QStringLiteral(
                         "QPushButton{background:%1;color:#FFFFFF;border:none;"
                         "border-radius:10px;font-size:15px;font-weight:bold;"
                         "padding:10px 20px;}"
                         "QPushButton:pressed{background:#0F172A;}"
                         "QPushButton:disabled{background:#94A3B8;}")
                         .arg(bg));
    return b;
}

QPushButton* smallButton(const QString& text, QWidget* parent)
{
    auto* b = new QPushButton(text, parent);
    b->setMinimumHeight(40);
    b->setStyleSheet(QStringLiteral(
        "QPushButton{background:#1E293B;color:#F8FAFC;border:none;border-radius:8px;"
        "font-size:13px;font-weight:bold;padding:6px 14px;}"
        "QPushButton:pressed{background:#0F172A;}"));
    return b;
}

QGroupBox* groupBox(const QString& title, QWidget* parent)
{
    auto* g = new QGroupBox(title, parent);
    g->setStyleSheet(QStringLiteral(
        "QGroupBox{font-weight:bold;color:#0F172A;border:1px solid #E2E8F0;"
        "border-radius:10px;margin-top:12px;padding-top:14px;}"
        "QGroupBox::title{subcontrol-origin:margin;left:12px;padding:0 6px;}"));
    return g;
}

QLineEdit* lineEdit(const QString& placeholder, QWidget* parent)
{
    auto* e = new QLineEdit(parent);
    e->setPlaceholderText(placeholder);
    e->setMinimumHeight(40);
    e->setStyleSheet(QStringLiteral(
        "QLineEdit{border:1px solid #CBD5E1;border-radius:8px;padding:6px 10px;"
        "font-size:13px;background:#FFFFFF;}"));
    return e;
}

} // namespace

// ----------------------------------------------------------------- sol menü

void MainWindow::buildSidebar(QHBoxLayout* body)
{
    auto* side = new QWidget(this);
    side->setObjectName(QStringLiteral("Sidebar"));
    side->setFixedWidth(208);
    side->setStyleSheet(QStringLiteral(
        "QWidget#Sidebar{background:#0F172A;}"
        "QToolButton{color:#CBD5E1;background:transparent;border:none;border-radius:8px;"
        "padding:9px 10px;text-align:left;font-size:13px;}"
        "QToolButton:hover{background:#1E293B;color:#F8FAFC;}"
        "QToolButton:checked{background:#2563EB;color:#FFFFFF;font-weight:bold;}"
        "QLabel#SideTitle{color:#F8FAFC;}"
        "QLabel#SideHint{color:#64748B;font-size:11px;}"));

    auto* lay = new QVBoxLayout(side);
    lay->setContentsMargins(10, 14, 10, 12);
    lay->setSpacing(4);

    auto* brand = new QHBoxLayout;
    auto* icon = new QLabel(side);
    const QPixmap px(QStringLiteral(":/icons/optimuslock.png"));
    if (!px.isNull())
        icon->setPixmap(px.scaled(28, 28, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    auto* name = new QLabel(QStringLiteral("OptimusLock"), side);
    name->setObjectName(QStringLiteral("SideTitle"));
    QFont f = name->font();
    f.setBold(true);
    f.setPointSize(f.pointSize() + 1);
    name->setFont(f);
    brand->addWidget(icon);
    brand->addWidget(name);
    brand->addStretch(1);
    lay->addLayout(brand);

    auto* role = new QLabel(QStringLiteral("Öğretmen paneli"), side);
    role->setObjectName(QStringLiteral("SideHint"));
    lay->addWidget(role);
    lay->addSpacing(8);

    auto* group = new QButtonGroup(side);
    group->setExclusive(true);

    auto addNav = [this, side, lay, group](const QString& text, QStyle::StandardPixmap ico,
                                           int page) {
        auto* btn = new QToolButton(side);
        btn->setText(text);
        btn->setIcon(style()->standardIcon(ico));
        btn->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        btn->setCheckable(true);
        btn->setAutoRaise(true);
        btn->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        btn->setCursor(Qt::PointingHandCursor);
        group->addButton(btn);
        lay->addWidget(btn);
        connect(btn, &QToolButton::clicked, this, [this, page] { showPage(page); });
        m_navButtons.insert(page, btn);
    };

    addNav(QStringLiteral("Cihazlar"), QStyle::SP_ComputerIcon, 0);
    addNav(QStringLiteral("Uzaktan Kapat"), QStyle::SP_DialogCancelButton, 1);
    addNav(QStringLiteral("Ses && Mesaj"), QStyle::SP_MediaVolume, 2);
    addNav(QStringLiteral("Engeller && Görevler"), QStyle::SP_VistaShield, 3);
    addNav(QStringLiteral("Ekran && Dosya"), QStyle::SP_DesktopIcon, 4);
    addNav(QStringLiteral("Kapatılan"), QStyle::SP_FileDialogListView, 5);

    lay->addStretch(1);

    auto addFlatNav = [this, side, lay](const QString& text, QStyle::StandardPixmap ico) {
        auto* btn = new QToolButton(side);
        btn->setText(text);
        btn->setIcon(style()->standardIcon(ico));
        btn->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        btn->setAutoRaise(true);
        btn->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        btn->setCursor(Qt::PointingHandCursor);
        btn->setStyleSheet(QStringLiteral("color:#94A3B8;"));
        lay->addWidget(btn);
        return btn;
    };

    auto* settingsBtn = addFlatNav(QStringLiteral("Ayarlar"), QStyle::SP_FileDialogDetailedView);
    connect(settingsBtn, &QToolButton::clicked, this, [this] {
        SettingsDialog dlg(m_agent, this);
        dlg.exec();
    });

    auto* aboutBtn = addFlatNav(QStringLiteral("Hakkında"), QStyle::SP_DialogHelpButton);
    connect(aboutBtn, &QToolButton::clicked, this, &MainWindow::showAbout);

    lay->addSpacing(6);
    m_connLabel = new QLabel(QStringLiteral("● Bağlı"), side);
    m_connLabel->setStyleSheet(QStringLiteral("color:#22C55E; font-size:12px;"));
    lay->addWidget(m_connLabel);

    body->addWidget(side);
}

void MainWindow::showPage(int index)
{
    if (!m_pages)
        return;
    m_pages->setCurrentIndex(index);
    if (QToolButton* btn = m_navButtons.value(index, nullptr))
        btn->setChecked(true);
    if (index == 0)
        relayoutCards();
}

void MainWindow::showAbout()
{
    QMessageBox::about(
        this, QStringLiteral("Hakkında — OptimusLock"),
        QStringLiteral("<b>OptimusLock 1.0.0</b><br>"
                       "Sınıf bilgisayarları için izleme, kilitleme, "
                       "engelleme ve dosya paylaşımı.<br><br>"
                       "Windows ve Pardus (Debian) için.<br>"
                       "<a href=\"https://optimuslock.netlify.app/\">"
                       "optimuslock.netlify.app</a>"));
}

QLabel* MainWindow::makeTargetLabel()
{
    auto* l = new QLabel(this);
    l->setObjectName(QStringLiteral("SummaryLabel"));
    l->setWordWrap(true);
    l->setText(currentTargetText());
    m_targetLabels.append(l);
    return l;
}

QString MainWindow::currentTargetText() const
{
    const auto items = m_deviceTable ? m_deviceTable->selectedItems() : QList<QTableWidgetItem*>();
    if (!items.isEmpty()) {
        const int row = items.first()->row();
        if (row >= 0 && row < m_devices.size())
            return QStringLiteral("Hedef: %1  (değiştirmek için Cihazlar sayfasından seçin)")
                .arg(m_devices.at(row).name);
    }
    return QStringLiteral("Hedef: seçim yok → komut tüm bilgisayarlara gider");
}

bool MainWindow::askTarget(const QString& islem, QString* target)
{
    bool ok = false;
    const QString t = resolveTarget(&ok);
    if (!ok)
        return false;

    QString hedef = QStringLiteral("Tüm bilgisayarlar");
    for (const Device& d : m_devices) {
        if (d.id == t) {
            hedef = d.name;
            break;
        }
    }
    const QString msg =
        QStringLiteral("İşlem: %1\nHedef: %2\n\nGönderilsin mi?").arg(islem, hedef);
    if (QMessageBox::question(this, islem, msg, QMessageBox::Yes | QMessageBox::No,
                              QMessageBox::No)
        != QMessageBox::Yes)
        return false;
    *target = t;
    return true;
}

// ------------------------------------------------------- Uzaktan Kapat sayfası

QWidget* MainWindow::buildPowerPage()
{
    auto* page = new QWidget(this);
    auto* v = new QVBoxLayout(page);
    v->setContentsMargins(26, 20, 26, 16);
    v->setSpacing(12);

    v->addWidget(pageTitle(QStringLiteral("Uzaktan Kapat"), page));

    auto* sub = new QLabel(
        QStringLiteral("Seçili bilgisayarı kapatın, yeniden başlatın ya da oturumunu "
                       "kapatın. Seçim yoksa komut sınıftaki tüm bilgisayarlara gider."),
        page);
    sub->setObjectName(QStringLiteral("SubtitleLabel"));
    sub->setWordWrap(true);
    v->addWidget(sub);

    v->addWidget(makeTargetLabel());

    auto* grid = new QGridLayout;
    grid->setHorizontalSpacing(12);
    grid->setVerticalSpacing(12);

    auto* shutBtn = bigButton(QStringLiteral("Kapat"), QStringLiteral("#DC2626"), page);
    shutBtn->setToolTip(QStringLiteral("Seçili bilgisayarı 5 saniye içinde kapatır."));
    auto* restartBtn =
        bigButton(QStringLiteral("Yeniden Başlat"), QStringLiteral("#F59E0B"), page);
    restartBtn->setToolTip(QStringLiteral("Seçili bilgisayarı yeniden başlatır."));
    auto* logoffBtn =
        bigButton(QStringLiteral("Oturumu Kapat"), QStringLiteral("#2563EB"), page);
    logoffBtn->setToolTip(QStringLiteral("Seçili bilgisayardaki kullanıcı oturumunu kapatır."));

    grid->addWidget(shutBtn, 0, 0);
    grid->addWidget(restartBtn, 0, 1);
    grid->addWidget(logoffBtn, 0, 2);
    v->addLayout(grid);

    connect(shutBtn, &QPushButton::clicked, this, &MainWindow::doShutdown);
    connect(restartBtn, &QPushButton::clicked, this, &MainWindow::doRestart);
    connect(logoffBtn, &QPushButton::clicked, this, &MainWindow::doLogoff);

    auto* note = new QLabel(
        QStringLiteral("Komutlar, hedef bilgisayarın OptimusLock uygulaması tarafından "
                       "birkaç saniye içinde uygulanır. Sonucu \"Kapatılan\" sayfasından "
                       "izleyebilirsiniz."),
        page);
    note->setObjectName(QStringLiteral("SubtitleLabel"));
    note->setWordWrap(true);
    v->addWidget(note);
    v->addStretch(1);
    return page;
}

void MainWindow::doShutdown()
{
    QString target;
    if (!askTarget(QStringLiteral("Bilgisayarı Kapat"), &target))
        return;
    sendCommandTo(target, QStringLiteral("shutdown"), QJsonObject{},
                  QStringLiteral("Kapatma komutu gönderildi (5 sn içinde kapanır)."));
}

void MainWindow::doRestart()
{
    QString target;
    if (!askTarget(QStringLiteral("Bilgisayarı Yeniden Başlat"), &target))
        return;
    sendCommandTo(target, QStringLiteral("restart"), QJsonObject{},
                  QStringLiteral("Yeniden başlatma komutu gönderildi."));
}

void MainWindow::doLogoff()
{
    QString target;
    if (!askTarget(QStringLiteral("Oturumu Kapat"), &target))
        return;
    sendCommandTo(target, QStringLiteral("logoff"), QJsonObject{},
                  QStringLiteral("Oturum kapatma komutu gönderildi."));
}

// --------------------------------------------------------- Ses & Mesaj sayfası

QWidget* MainWindow::buildSoundPage()
{
    auto* page = new QWidget(this);
    auto* v = new QVBoxLayout(page);
    v->setContentsMargins(26, 20, 26, 16);
    v->setSpacing(12);

    v->addWidget(pageTitle(QStringLiteral("Ses & Mesaj"), page));

    auto* sub = new QLabel(
        QStringLiteral("Seçili bilgisayarın sesini ayarlayın veya öğrenci ekranına "
                       "mesaj gönderin."),
        page);
    sub->setObjectName(QStringLiteral("SubtitleLabel"));
    sub->setWordWrap(true);
    v->addWidget(sub);

    v->addWidget(makeTargetLabel());

    auto* sesBox = groupBox(QStringLiteral("Ses"), page);
    auto* sg = new QHBoxLayout(sesBox);
    sg->setSpacing(10);

    auto* downBtn = new QPushButton(QStringLiteral("Sesi Kıs"), sesBox);
    auto* upBtn = new QPushButton(QStringLiteral("Sesi Aç"), sesBox);
    for (QPushButton* b : {downBtn, upBtn}) {
        b->setMinimumHeight(52);
        b->setStyleSheet(QStringLiteral(
            "QPushButton{background:#2563EB;color:#FFFFFF;border:none;border-radius:10px;"
            "font-size:15px;font-weight:bold;padding:8px 18px;}"
            "QPushButton:pressed{background:#0F172A;}"));
    }

    m_muteBtn = new QToolButton(sesBox);
    m_muteBtn->setText(QStringLiteral("Sesi Kes / Aç"));
    m_muteBtn->setCheckable(true);
    m_muteBtn->setMinimumHeight(52);
    m_muteBtn->setToolButtonStyle(Qt::ToolButtonTextOnly);
    m_muteBtn->setStyleSheet(QStringLiteral(
        "QToolButton{background:#7C3AED;color:#FFFFFF;border:none;border-radius:10px;"
        "font-size:15px;font-weight:bold;padding:8px 18px;}"
        "QToolButton:checked{background:#DC2626;}"));

    sg->addWidget(downBtn);
    sg->addWidget(upBtn);
    sg->addWidget(m_muteBtn);
    v->addWidget(sesBox);

    connect(downBtn, &QPushButton::clicked, this, &MainWindow::doVolumeDown);
    connect(upBtn, &QPushButton::clicked, this, &MainWindow::doVolumeUp);
    connect(m_muteBtn, &QToolButton::clicked, this, &MainWindow::doToggleMute);

    auto* msgBox = groupBox(QStringLiteral("Ekrana Mesaj"), page);
    auto* mg = new QVBoxLayout(msgBox);
    mg->setSpacing(8);

    m_msgEdit = new QTextEdit(msgBox);
    m_msgEdit->setPlaceholderText(
        QStringLiteral("Öğrencilere gösterilecek mesajı yazın..."));
    m_msgEdit->setMaximumHeight(130);
    m_msgEdit->setStyleSheet(QStringLiteral(
        "QTextEdit{border:1px solid #CBD5E1;border-radius:8px;padding:8px 10px;"
        "font-size:14px;background:#FFFFFF;}"));
    mg->addWidget(m_msgEdit);

    auto* sendRow = new QHBoxLayout;
    auto* sendBtn = new QPushButton(QStringLiteral("Mesajı Gönder"), msgBox);
    sendBtn->setMinimumHeight(46);
    sendBtn->setStyleSheet(QStringLiteral(
        "QPushButton{background:#059669;color:#FFFFFF;border:none;border-radius:10px;"
        "font-size:15px;font-weight:bold;padding:8px 20px;}"
        "QPushButton:pressed{background:#0F172A;}"));
    sendRow->addWidget(sendBtn);
    sendRow->addStretch(1);
    mg->addLayout(sendRow);
    v->addWidget(msgBox);

    connect(sendBtn, &QPushButton::clicked, this, &MainWindow::doSendMessage);

    auto* note = new QLabel(
        QStringLiteral("Mesaj, hedef bilgisayarın ekranında bildirim olarak görünür."),
        page);
    note->setObjectName(QStringLiteral("SubtitleLabel"));
    v->addWidget(note);
    v->addStretch(1);
    return page;
}

void MainWindow::doVolumeUp()
{
    sendToTarget(QStringLiteral("volume_up"), QJsonObject{},
                 QStringLiteral("Ses açma komutu gönderildi."));
}

void MainWindow::doVolumeDown()
{
    sendToTarget(QStringLiteral("volume_down"), QJsonObject{},
                 QStringLiteral("Sesi kısma komutu gönderildi."));
}

void MainWindow::doToggleMute()
{
    QJsonObject payload;
    payload.insert(QStringLiteral("enabled"),
                   m_muteBtn && m_muteBtn->isChecked());
    sendToTarget(QStringLiteral("mute"), payload,
                 m_muteBtn && m_muteBtn->isChecked()
                     ? QStringLiteral("Ses kesme komutu gönderildi.")
                     : QStringLiteral("Sesi açma komutu gönderildi."));
}

void MainWindow::doSendMessage()
{
    const QString text = m_msgEdit ? m_msgEdit->toPlainText().trimmed() : QString();
    if (text.isEmpty()) {
        QMessageBox::information(this, QStringLiteral("Mesaj"),
                                 QStringLiteral("Önce bir mesaj yazın."));
        return;
    }
    QJsonObject payload;
    payload.insert(QStringLiteral("title"), QStringLiteral("Öğretmen Mesajı"));
    payload.insert(QStringLiteral("message"), text);
    sendToTarget(QStringLiteral("message"), payload,
                 QStringLiteral("Mesaj gönderildi."));
}

// -------------------------------------------------- Engeller & Görevler sayfası

QWidget* MainWindow::buildGuardPage()
{
    auto* page = new QWidget(this);
    auto* v = new QVBoxLayout(page);
    v->setContentsMargins(26, 20, 26, 16);
    v->setSpacing(12);

    v->addWidget(pageTitle(QStringLiteral("Engeller & Görevler"), page));

    auto* sub = new QLabel(
        QStringLiteral("Siteleri ve uygulamaları engelleyin, çalışan görevleri sonlandırın, "
                       "sistem korumalarını açıp kapatın."),
        page);
    sub->setObjectName(QStringLiteral("SubtitleLabel"));
    sub->setWordWrap(true);
    v->addWidget(sub);

    v->addWidget(makeTargetLabel());

    // Web engelleme
    auto* webBox = groupBox(QStringLiteral("Web Sitesi Engelleme"), page);
    auto* wg = new QHBoxLayout(webBox);
    m_webEdit = lineEdit(QStringLiteral("ornek.com"), webBox);
    auto* webAddBtn = smallButton(QStringLiteral("Engelle"), webBox);
    auto* webDelBtn = smallButton(QStringLiteral("Engeli Kaldır…"), webBox);
    wg->addWidget(m_webEdit, 1);
    wg->addWidget(webAddBtn);
    wg->addWidget(webDelBtn);
    v->addWidget(webBox);
    connect(webAddBtn, &QPushButton::clicked, this, &MainWindow::doWebBlock);
    connect(webDelBtn, &QPushButton::clicked, this, &MainWindow::doWebUnblock);

    // Uygulama engelleme
    auto* appBox = groupBox(QStringLiteral("Uygulama Engelleme"), page);
    auto* ag = new QHBoxLayout(appBox);
    m_appEdit = lineEdit(QStringLiteral("oyun.exe"), appBox);
    auto* appAddBtn = smallButton(QStringLiteral("Engelle"), appBox);
    auto* appDelBtn = smallButton(QStringLiteral("Engeli Kaldır…"), appBox);
    ag->addWidget(m_appEdit, 1);
    ag->addWidget(appAddBtn);
    ag->addWidget(appDelBtn);
    v->addWidget(appBox);
    connect(appAddBtn, &QPushButton::clicked, this, &MainWindow::doAppBlock);
    connect(appDelBtn, &QPushButton::clicked, this, &MainWindow::doAppUnblock);

    // Görevleri sonlandır
    auto* taskBox = groupBox(QStringLiteral("Görevleri Sonlandır"), page);
    auto* tg = new QHBoxLayout(taskBox);
    m_taskEdit = lineEdit(QStringLiteral("proses adı (ör. game.exe)"), taskBox);
    auto* killBtn = smallButton(QStringLiteral("Sonlandır"), taskBox);
    tg->addWidget(m_taskEdit, 1);
    tg->addWidget(killBtn);
    v->addWidget(taskBox);
    connect(killBtn, &QPushButton::clicked, this, &MainWindow::doKillTask);

    // Sistem korumaları
    auto* sysBox = groupBox(QStringLiteral("Sistem Koruma"), page);
    auto* sg2 = new QHBoxLayout(sysBox);
    sg2->setSpacing(10);

    m_guardPageBtn = new QToolButton(sysBox);
    m_guardPageBtn->setText(QStringLiteral("Görev Yöneticisi Engeli"));
    m_guardPageBtn->setCheckable(true);
    m_guardPageBtn->setMinimumHeight(48);
    m_guardPageBtn->setToolButtonStyle(Qt::ToolButtonTextOnly);
    m_guardPageBtn->setStyleSheet(QStringLiteral(
        "QToolButton{background:#1E293B;color:#F8FAFC;border:none;border-radius:8px;"
        "font-size:13px;font-weight:bold;padding:8px 14px;}"
        "QToolButton:checked{background:#16A34A;color:#FFFFFF;}"));
    m_guardPageBtn->setToolTip(
        QStringLiteral("Açıkken öğrenciler Görev Yöneticisi'ni açamaz."));

    m_autoStartBtn = new QToolButton(sysBox);
    m_autoStartBtn->setText(QStringLiteral("Otomatik Başlatma"));
    m_autoStartBtn->setCheckable(true);
    m_autoStartBtn->setMinimumHeight(48);
    m_autoStartBtn->setToolButtonStyle(Qt::ToolButtonTextOnly);
    m_autoStartBtn->setStyleSheet(QStringLiteral(
        "QToolButton{background:#1E293B;color:#F8FAFC;border:none;border-radius:8px;"
        "font-size:13px;font-weight:bold;padding:8px 14px;}"
        "QToolButton:checked{background:#16A34A;color:#FFFFFF;}"));
    m_autoStartBtn->setToolTip(
        QStringLiteral("Seçili bilgisayarda OptimusLock'un açılışta başlamasını sağlar."));

    auto* shortcutBtn = smallButton(QStringLiteral("Masaüstü Kısayolu Oluştur"), sysBox);

    sg2->addWidget(m_guardPageBtn);
    sg2->addWidget(m_autoStartBtn);
    sg2->addWidget(shortcutBtn);
    sg2->addStretch(1);
    v->addWidget(sysBox);

    connect(m_guardPageBtn, &QToolButton::clicked, this, &MainWindow::doTaskGuard);
    connect(m_autoStartBtn, &QToolButton::clicked, this, &MainWindow::doAutoStart);
    connect(shortcutBtn, &QPushButton::clicked, this, &MainWindow::doDesktopShortcut);

    auto* note = new QLabel(
        QStringLiteral("Engel listeleri tüm sınıfa uygulanır; görev ve koruma komutları "
                       "seçili bilgisayara (seçim yoksa hepsine) gider."),
        page);
    note->setObjectName(QStringLiteral("SubtitleLabel"));
    note->setWordWrap(true);
    v->addWidget(note);
    v->addStretch(1);
    return page;
}

void MainWindow::doWebBlock()
{
    const QString value = m_webEdit ? m_webEdit->text().trimmed() : QString();
    if (value.isEmpty()) {
        QMessageBox::information(this, QStringLiteral("Web Engelleme"),
                                 QStringLiteral("Engellenecek site adını yazın "
                                                "(örnek: ornek.com)."));
        return;
    }
    m_agent->addBlockEntry(QStringLiteral("web"), value,
                           [this, value](bool ok, const QJsonDocument&,
                                         const QString& err) {
                               if (!ok) {
                                   QMessageBox::warning(
                                       this, QStringLiteral("Web Engelleme"),
                                       QStringLiteral("Eklenemedi:\n%1").arg(err));
                                   return;
                               }
                               if (m_webEdit)
                                   m_webEdit->clear();
                               m_agent->sendCommand(
                                   QString(), QStringLiteral("reload"), QJsonObject{},
                                   [this, value](bool ok2, const QJsonDocument&,
                                                 const QString& err2) {
                                       m_statusLabel->setText(
                                           ok2 ? QStringLiteral("'%1' engellendi; "
                                                                "listeler yenilendi.")
                                                     .arg(value)
                                               : QStringLiteral("Engellendi, yenileme "
                                                                "gönderilemedi: %1")
                                                     .arg(err2));
                                       refreshNow();
                                   });
                           });
}

void MainWindow::doWebUnblock()
{
    BlockListDialog dlg(QStringLiteral("web"), m_agent, this);
    dlg.exec();
    refreshNow();
}

void MainWindow::doAppBlock()
{
    const QString value = m_appEdit ? m_appEdit->text().trimmed() : QString();
    if (value.isEmpty()) {
        QMessageBox::information(this, QStringLiteral("Uygulama Engelleme"),
                                 QStringLiteral("Engellenecek uygulamayı yazın "
                                                "(örnek: oyun.exe)."));
        return;
    }
    m_agent->addBlockEntry(QStringLiteral("app"), value,
                           [this, value](bool ok, const QJsonDocument&,
                                         const QString& err) {
                               if (!ok) {
                                   QMessageBox::warning(
                                       this, QStringLiteral("Uygulama Engelleme"),
                                       QStringLiteral("Eklenemedi:\n%1").arg(err));
                                   return;
                               }
                               if (m_appEdit)
                                   m_appEdit->clear();
                               m_agent->sendCommand(
                                   QString(), QStringLiteral("reload"), QJsonObject{},
                                   [this, value](bool ok2, const QJsonDocument&,
                                                 const QString& err2) {
                                       m_statusLabel->setText(
                                           ok2 ? QStringLiteral("'%1' engellendi; "
                                                                "listeler yenilendi.")
                                                     .arg(value)
                                               : QStringLiteral("Engellendi, yenileme "
                                                                "gönderilemedi: %1")
                                                     .arg(err2));
                                       refreshNow();
                                   });
                           });
}

void MainWindow::doAppUnblock()
{
    BlockListDialog dlg(QStringLiteral("app"), m_agent, this);
    dlg.exec();
    refreshNow();
}

void MainWindow::doKillTask()
{
    const QString name = m_taskEdit ? m_taskEdit->text().trimmed() : QString();
    if (name.isEmpty()) {
        QMessageBox::information(this, QStringLiteral("Görev Sonlandır"),
                                 QStringLiteral("Sonlandırılacak proses adını yazın "
                                                "(örnek: game.exe)."));
        return;
    }
    QJsonObject payload;
    payload.insert(QStringLiteral("name"), name);
    sendToTarget(QStringLiteral("kill_task"), payload,
                 QStringLiteral("Sonlandırma komutu gönderildi."));
}

void MainWindow::doTaskGuard(bool on)
{
    m_updatingUi = true;
    if (m_guardAction)
        m_guardAction->setChecked(on);
    if (m_guardPageBtn)
        m_guardPageBtn->setChecked(on);
    m_updatingUi = false;

    QJsonObject payload;
    payload.insert(QStringLiteral("enabled"), on);
    sendToTarget(QStringLiteral("taskguard"), payload,
                 on ? QStringLiteral("Görev yöneticisi engeli açıldı.")
                    : QStringLiteral("Görev yöneticisi engeli kapatıldı."));
}

void MainWindow::doAutoStart(bool on)
{
    QJsonObject payload;
    payload.insert(QStringLiteral("enabled"), on);
    sendToTarget(QStringLiteral("autostart"), payload,
                 on ? QStringLiteral("Otomatik başlatma açıldı.")
                    : QStringLiteral("Otomatik başlatma kapatıldı."));
}

void MainWindow::doDesktopShortcut()
{
    sendToTarget(QStringLiteral("desktop_shortcut"), QJsonObject{},
                 QStringLiteral("Masaüstü kısayolu komutu gönderildi."));
}

// -------------------------------------------------------- Ekran & Dosya sayfası

QWidget* MainWindow::buildScreenPage()
{
    auto* page = new QWidget(this);
    auto* v = new QVBoxLayout(page);
    v->setContentsMargins(26, 20, 26, 16);
    v->setSpacing(12);

    v->addWidget(pageTitle(QStringLiteral("Ekran & Dosya"), page));

    auto* sub = new QLabel(
        QStringLiteral("Seçili bilgisayarın ekran görüntüsünü alın, canlı izleyin, "
                       "dosya gönderin veya bir yol/adres açtırın."),
        page);
    sub->setObjectName(QStringLiteral("SubtitleLabel"));
    sub->setWordWrap(true);
    v->addWidget(sub);

    v->addWidget(makeTargetLabel());

    auto* shotBtn =
        bigButton(QStringLiteral("Ekran Görüntüsü Al"), QStringLiteral("#059669"), page);
    shotBtn->setToolTip(
        QStringLiteral("Görüntü, hedef bilgisayarın masaüstüne kaydedilir."));
    v->addWidget(shotBtn);
    connect(shotBtn, &QPushButton::clicked, this, &MainWindow::doScreenshot);

    auto* row = new QHBoxLayout;
    row->setSpacing(10);
    auto* liveBtn = new QPushButton(QStringLiteral("Canlı İzle"), page);
    auto* ctrlBtn = new QPushButton(QStringLiteral("İzleme ve Kontrol"), page);
    auto* fileBtn = new QPushButton(QStringLiteral("Dosya Gönder…"), page);
    for (QPushButton* b : {liveBtn, ctrlBtn, fileBtn}) {
        b->setMinimumHeight(50);
        b->setStyleSheet(QStringLiteral(
            "QPushButton{background:#2563EB;color:#FFFFFF;border:none;border-radius:10px;"
            "font-size:14px;font-weight:bold;padding:8px 16px;}"
            "QPushButton:pressed{background:#0F172A;}"));
    }
    row->addWidget(liveBtn);
    row->addWidget(ctrlBtn);
    row->addWidget(fileBtn);
    row->addStretch(1);
    v->addLayout(row);

    connect(liveBtn, &QPushButton::clicked, this, &MainWindow::openLiveView);
    connect(ctrlBtn, &QPushButton::clicked, this, &MainWindow::openControl);
    connect(fileBtn, &QPushButton::clicked, this, &MainWindow::sendFileToTarget);

    // Ekranı Paylaş: öğretmen ekranı tüm öğrencilere tam ekran gider
    m_shareBtn = new QToolButton(page);
    m_shareBtn->setText(QStringLiteral("Ekranı Paylaş"));
    m_shareBtn->setCheckable(true);
    m_shareBtn->setMinimumHeight(56);
    m_shareBtn->setToolButtonStyle(Qt::ToolButtonTextOnly);
    m_shareBtn->setStyleSheet(QStringLiteral(
        "QToolButton{background:#1E293B;color:#F8FAFC;border:none;border-radius:10px;"
        "font-size:15px;font-weight:bold;padding:10px 16px;}"
        "QToolButton:checked{background:#DC2626;color:#FFFFFF;}"));
    m_shareBtn->setToolTip(QStringLiteral(
        "Öğretmen ekranını tüm öğrenci bilgisayarlarında tam ekran gösterir. "
        "Öğrenciler bu ekranı klavyeyle kapatamaz; yalnızca bu düğme durdurur."));
    v->addWidget(m_shareBtn);
    connect(m_shareBtn, &QToolButton::clicked, this, &MainWindow::doScreenShare);

    auto* shareNote = new QLabel(
        QStringLiteral("Paylaşım sınıfa gider: öğrenciler öğretmen ekranını tam ekran, "
                       "kapatılamaz biçimde görür (Esc, Alt+F4 vb. tuşlar çalışmaz). "
                       "Sunucu tarafında 5901 portu (TCP) açık olmalıdır."),
        page);
    shareNote->setObjectName(QStringLiteral("SubtitleLabel"));
    shareNote->setWordWrap(true);
    v->addWidget(shareNote);

    auto* pathBox = groupBox(QStringLiteral("Yol / Adres Aç"), page);
    auto* pg = new QHBoxLayout(pathBox);
    m_pathEdit = lineEdit(QStringLiteral("C:\\Klasör  veya  https://site.com"), pathBox);
    auto* openBtn = smallButton(QStringLiteral("Aç"), pathBox);
    pg->addWidget(m_pathEdit, 1);
    pg->addWidget(openBtn);
    v->addWidget(pathBox);
    connect(openBtn, &QPushButton::clicked, this, &MainWindow::doOpenPath);

    auto* note = new QLabel(
        QStringLiteral("Ekran görüntüsü hedef bilgisayarın masaüstüne "
                       "\"OptimusLock-Ekran-…png\" olarak kaydedilir."),
        page);
    note->setObjectName(QStringLiteral("SubtitleLabel"));
    note->setWordWrap(true);
    v->addWidget(note);
    v->addStretch(1);
    return page;
}

void MainWindow::doScreenshot()
{
    sendToTarget(QStringLiteral("screenshot"), QJsonObject{},
                 QStringLiteral("Ekran görüntüsü komutu gönderildi."));
}

void MainWindow::doOpenPath()
{
    const QString path = m_pathEdit ? m_pathEdit->text().trimmed() : QString();
    if (path.isEmpty()) {
        QMessageBox::information(this, QStringLiteral("Yol / Adres Aç"),
                                 QStringLiteral("Açılacak yol veya adresi yazın."));
        return;
    }
    QJsonObject payload;
    payload.insert(QStringLiteral("path"), path);
    sendToTarget(QStringLiteral("open_path"), payload,
                 QStringLiteral("Yol açma komutu gönderildi."));
}

void MainWindow::doScreenShare(bool on)
{
    // Paylaşım her zaman tüm sınıfa gider (hedef seçimi yok).
    const auto setButtonState = [this](bool state) {
        if (!m_shareBtn)
            return;
        m_updatingUi = true;
        m_shareBtn->setChecked(state);
        m_shareBtn->setText(state ? QStringLiteral("Ekranı Durdur")
                                  : QStringLiteral("Ekranı Paylaş"));
        m_updatingUi = false;
    };

    QJsonObject payload;
    payload.insert(QStringLiteral("enabled"), on);
    if (on) {
        const QString ip = Platform::localIp();
        if (ip.isEmpty()) {
            setButtonState(false);
            QMessageBox::warning(this, QStringLiteral("Ekranı Paylaş"),
                                 QStringLiteral("Ağ IP adresi bulunamadı — "
                                                "bilgisayar ağa bağlı olmayabilir."));
            return;
        }
        payload.insert(QStringLiteral("teacher_ip"), ip);
        payload.insert(QStringLiteral("teacher_id"), m_agent->config().deviceId);
        payload.insert(QStringLiteral("port"), int(ScreenStreamer::kPort));
    }

    setButtonState(on);

    m_agent->sendCommand(QString(), QStringLiteral("screen_share"), payload,
                         [this, on, setButtonState](bool sent, const QJsonDocument&,
                                                    const QString& err) {
                             if (sent) {
                                 m_statusLabel->setText(
                                     on ? QStringLiteral("Ekran paylaşımı başladı — "
                                                         "tüm bilgisayarlara gönderildi.")
                                        : QStringLiteral("Ekran paylaşımı durduruldu."));
                                 refreshNow();
                             } else {
                                 setButtonState(!on);
                                 m_statusLabel->setText(
                                     QStringLiteral("Komut gönderilemedi: %1").arg(err));
                                 QMessageBox::warning(
                                     this, QStringLiteral("Hata"),
                                     QStringLiteral("Komut gönderilemedi:\n%1").arg(err));
                             }
                         });
}

// -------------------------------------------------------------- Kapatılan sayfası

QWidget* MainWindow::buildLogPage()
{
    auto* page = new QWidget(this);
    auto* v = new QVBoxLayout(page);
    v->setContentsMargins(26, 20, 26, 16);
    v->setSpacing(12);

    auto* head = new QHBoxLayout;
    head->addWidget(pageTitle(QStringLiteral("Kapatılan"), page));
    head->addStretch(1);
    auto* refreshBtn = smallButton(QStringLiteral("Yenile"), page);
    head->addWidget(refreshBtn);
    v->addLayout(head);
    connect(refreshBtn, &QPushButton::clicked, this, &MainWindow::refreshNow);

    auto* sub = new QLabel(
        QStringLiteral("Gönderilen komutların sonuçları: bekliyor, tamamlandı ya da "
                       "başarısız (hata açıklamasıyla)."),
        page);
    sub->setObjectName(QStringLiteral("SubtitleLabel"));
    sub->setWordWrap(true);
    v->addWidget(sub);

    m_allLogTable = new QTableWidget(page);
    m_allLogTable->setColumnCount(5);
    m_allLogTable->setHorizontalHeaderLabels({
        QStringLiteral("Zaman"),
        QStringLiteral("Hedef"),
        QStringLiteral("Komut"),
        QStringLiteral("Durum"),
        QStringLiteral("Hata"),
    });
    m_allLogTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_allLogTable->horizontalHeader()->setSectionResizeMode(4, QHeaderView::Stretch);
    m_allLogTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_allLogTable->setAlternatingRowColors(true);
    m_allLogTable->verticalHeader()->setVisible(false);
    m_allLogTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    v->addWidget(m_allLogTable, 1);
    return page;
}
