// Copyright (c) 2026 The Forjacoin developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#ifndef BITCOIN_QT_MININGPAGE_H
#define BITCOIN_QT_MININGPAGE_H

#include <QElapsedTimer>
#include <QWidget>

class ClientModel;
class WalletModel;

QT_BEGIN_NAMESPACE
class QLabel;
class QPushButton;
class QSpinBox;
class QTimer;
QT_END_NAMESPACE

/** Tab to mine alone with the processor. The coins go to the wallet that is open. */
class MiningPage : public QWidget
{
    Q_OBJECT

public:
    explicit MiningPage(QWidget* parent = nullptr);
    void setClientModel(ClientModel* model);
    void setWalletModel(WalletModel* model);
    static QString tabText();
    static QString tabTip();

private Q_SLOTS:
    void toggle();
    void refresh();

private:
    QString address(QString& error);

    ClientModel* m_client{nullptr};
    WalletModel* m_wallet{nullptr};
    QTimer* m_timer;
    QElapsedTimer m_clock;
    quint64 m_last_hashes{0};
    double m_speed{0};
    bool m_was_running{false};
    QSpinBox* m_threads;
    QPushButton* m_button;
    QLabel *m_status, *m_rate, *m_time, *m_blocks, *m_earned, *m_address, *m_note;
};

#endif // BITCOIN_QT_MININGPAGE_H
