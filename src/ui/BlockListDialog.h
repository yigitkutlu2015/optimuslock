#pragma once

#include <QDialog>

class Agent;
class QLineEdit;
class QTableWidget;

// Web site / uygulama engelleme listesi yönetimi (öğretmen).
class BlockListDialog : public QDialog {
    Q_OBJECT
public:
    // kind: "web" | "app"
    BlockListDialog(const QString& kind, Agent* agent, QWidget* parent = nullptr);

private slots:
    void reload();
    void addEntry();
    void removeSelected();

private:
    QString m_kind;
    Agent* m_agent = nullptr;
    QTableWidget* m_table = nullptr;
    QLineEdit* m_input = nullptr;
};
