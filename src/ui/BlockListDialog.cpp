#include "BlockListDialog.h"

#include "core/Agent.h"

#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

BlockListDialog::BlockListDialog(const QString& kind, Agent* agent, QWidget* parent)
    : QDialog(parent)
    , m_kind(kind)
    , m_agent(agent)
{
    const bool isWeb = (kind == QLatin1String("web"));
    setWindowTitle(isWeb ? QStringLiteral("Web Site Engelleme Listesi")
                         : QStringLiteral("Uygulama Engelleme Listesi"));
    setModal(true);
    resize(560, 460);

    auto* root = new QVBoxLayout(this);

    auto* hint = new QLabel(
        isWeb ? QStringLiteral("Engellenen alan adları (örn. oyunsitesi.com). Engelleme hosts "
                               "dosyası üzerinden yapılır ve tüm tarayıcılarda etkili olur.")
              : QStringLiteral("Engellenen uygulama dosya adları (örn. oyun.exe). Liste, "
                               "program her açılmaya çalıştığında otomatik kapatılır."),
        this);
    hint->setObjectName(QStringLiteral("HintLabel"));
    hint->setWordWrap(true);
    root->addWidget(hint);

    m_table = new QTableWidget(this);
    m_table->setColumnCount(3);
    m_table->setHorizontalHeaderLabels({QStringLiteral("Değer"), QStringLiteral("Durum"),
                                        QStringLiteral("Eklenme")});
    m_table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->verticalHeader()->setVisible(false);
    root->addWidget(m_table, 1);

    auto* addRow = new QHBoxLayout;
    m_input = new QLineEdit(this);
    m_input->setPlaceholderText(isWeb ? QStringLiteral("ornek.com")
                                      : QStringLiteral("uygulama.exe"));
    auto* addBtn = new QPushButton(QStringLiteral("Ekle"), this);
    auto* removeBtn = new QPushButton(QStringLiteral("Seçileni Kaldır"), this);
    auto* refreshBtn = new QPushButton(QStringLiteral("Yenile"), this);
    auto* closeBtn = new QPushButton(QStringLiteral("Kapat"), this);
    addRow->addWidget(m_input, 1);
    addRow->addWidget(addBtn);
    addRow->addWidget(removeBtn);
    addRow->addWidget(refreshBtn);
    addRow->addWidget(closeBtn);
    root->addLayout(addRow);

    connect(addBtn, &QPushButton::clicked, this, &BlockListDialog::addEntry);
    connect(m_input, &QLineEdit::returnPressed, this, &BlockListDialog::addEntry);
    connect(removeBtn, &QPushButton::clicked, this, &BlockListDialog::removeSelected);
    connect(refreshBtn, &QPushButton::clicked, this, &BlockListDialog::reload);
    connect(closeBtn, &QPushButton::clicked, this, &QDialog::accept);

    reload();
}

void BlockListDialog::reload()
{
    if (!m_agent)
        return;
    m_agent->fetchBlocklist(m_kind, [this](bool ok, const QList<BlockEntry>& entries,
                                           const QString& err) {
            if (!ok) {
                QMessageBox::warning(this, QStringLiteral("Hata"),
                                     QStringLiteral("Liste alınamadı:\n%1").arg(err));
                return;
            }
            m_table->setRowCount(0);
            m_table->setRowCount(entries.size());
            for (int i = 0; i < entries.size(); ++i) {
                const BlockEntry& e = entries.at(i);
                auto* v = new QTableWidgetItem(e.value);
                v->setData(Qt::UserRole, e.id);
                m_table->setItem(i, 0, v);
                m_table->setItem(i, 1,
                                 new QTableWidgetItem(e.enabled ? QStringLiteral("Aktif")
                                                                : QStringLiteral("Pasif")));
                m_table->setItem(i, 2,
                                 new QTableWidgetItem(
                                     e.createdAt.isValid()
                                         ? e.createdAt.toLocalTime().toString(
                                               QStringLiteral("dd.MM.yyyy hh:mm"))
                                         : QStringLiteral("-")));
            }
        });
}

void BlockListDialog::addEntry()
{
    const QString value = m_input->text().trimmed();
    if (value.isEmpty() || !m_agent)
        return;

    m_agent->addBlockEntry(m_kind, value, [this, value](bool ok, const QJsonDocument&,
                                                        const QString& err) {
        if (!ok) {
            QMessageBox::warning(this, QStringLiteral("Ekleme Hatası"),
                                 QStringLiteral("Eklenemedi:\n%1").arg(err));
            return;
        }
        m_input->clear();
        reload();
        // Öğrenci bilgisayarlarının listeyi anında alması için yenileme komutu gönder
        m_agent->reloadTargets(QString());
    });
}

void BlockListDialog::removeSelected()
{
    const auto items = m_table->selectedItems();
    if (items.isEmpty()) {
        QMessageBox::information(this, QStringLiteral("Seçim"),
                                 QStringLiteral("Kaldırmak için listeden bir satır seçin."));
        return;
    }
    const int row = items.first()->row();
    QTableWidgetItem* idItem = m_table->item(row, 0);
    if (!idItem || !m_agent)
        return;
    const QString id = idItem->data(Qt::UserRole).toString();

    m_agent->removeBlockEntry(id, [this](bool ok, const QJsonDocument&, const QString& err) {
        if (!ok) {
            QMessageBox::warning(this, QStringLiteral("Kaldırma Hatası"),
                                 QStringLiteral("Kaldırılamadı:\n%1").arg(err));
            return;
        }
        reload();
        m_agent->reloadTargets(QString());
    });
}
