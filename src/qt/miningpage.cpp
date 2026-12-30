// Copyright (c) 2026 The Forjacoin developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include <qt/miningpage.h>

#include <qt/bitcoinunits.h>
#include <qt/clientmodel.h>
#include <qt/optionsmodel.h>
#include <qt/walletmodel.h>

#include <interfaces/node.h>
#include <interfaces/wallet.h>
#include <key_io.h>
#include <outputtype.h>
#include <solominer.h>

#include <QCoreApplication>
#include <QFont>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <QSpinBox>
#include <QThread>
#include <QTimer>
#include <QVBoxLayout>

namespace {
const char* const LABEL = "Mining";

/** The translations of the wallet come from the original project and know nothing about this tab */
QString L(const char* en, const char* es)
{
    static const bool spanish = QCoreApplication::translate("BitcoinGUI", "&Send").contains("Enviar");
    return QString::fromUtf8(spanish ? es : en);
}

QString Speed(double hs)
{
    if (hs >= 1e6) return QString::number(hs / 1e6, 'f', 2) + " MH/s";
    if (hs >= 1e3) return QString::number(hs / 1e3, 'f', 2) + " kH/s";
    return QString::number(hs, 'f', 0) + " H/s";
}

QString Duration(double s)
{
    if (s < 90) return L("%1 seconds", "%1 segundos").arg(std::max(1, qRound(s)));
    if (s < 90 * 60) return L("%1 minutes", "%1 minutos").arg(qRound(s / 60));
    if (s < 48 * 3600) return L("%1 hours", "%1 horas").arg(qRound(s / 3600));
    if (s < 730 * 86400.0) return L("%1 days", "%1 días").arg(qRound(s / 86400));
    return L("years", "años");
}
} // namespace

QString MiningPage::tabText() { return L("&Mine", "&Minar"); }
QString MiningPage::tabTip() { return L("Mine Forjacoin with your processor", "Minar Forjacoin con tu procesador"); }

MiningPage::MiningPage(QWidget* parent) : QWidget(parent)
{
    const int cores = std::max(1, QThread::idealThreadCount());

    QLabel* title = new QLabel(L("Mine with this computer", "Minar con este ordenador"));
    QFont font = title->font();
    font.setPointSizeF(font.pointSizeF() * 1.6);
    font.setBold(true);
    title->setFont(font);
    QLabel* intro = new QLabel(L(
        "You mine on your own, without a pool. If you find a block, the whole reward goes to this wallet. It uses electricity and makes the processor work hard, so choose how many cores you want to give it.",
        "Minas por tu cuenta, sin pool. Si encuentras un bloque, la recompensa entera llega a esta cartera. Gasta electricidad y hace trabajar al procesador, así que elige cuántos núcleos quieres dedicarle."));
    intro->setWordWrap(true);

    m_threads = new QSpinBox;
    m_threads->setObjectName("miningThreads");
    m_threads->setRange(1, cores);
    m_threads->setValue(qBound(1, QSettings().value("nMiningThreads", std::max(1, cores / 2)).toInt(), cores));
    m_threads->setMinimumWidth(80);
    m_button = new QPushButton;
    m_button->setObjectName("miningButton");
    m_button->setMinimumSize(170, 36);
    QHBoxLayout* controls = new QHBoxLayout;
    controls->addWidget(new QLabel(L("Cores:", "Núcleos:")));
    controls->addWidget(m_threads);
    controls->addWidget(new QLabel(L("of %1", "de %1").arg(cores)));
    controls->addSpacing(20);
    controls->addWidget(m_button);
    controls->addStretch();

    m_status = new QLabel;
    m_rate = new QLabel;
    m_time = new QLabel;
    m_blocks = new QLabel;
    m_earned = new QLabel;
    m_address = new QLabel("-");
    m_address->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_note = new QLabel;
    m_note->setWordWrap(true);
    QFormLayout* form = new QFormLayout;
    form->setHorizontalSpacing(24);
    form->setVerticalSpacing(10);
    form->addRow(L("Status:", "Estado:"), m_status);
    form->addRow(L("Your speed:", "Tu velocidad:"), m_rate);
    form->addRow(L("One block every:", "Un bloque cada:"), m_time);
    form->addRow(L("Blocks found:", "Bloques encontrados:"), m_blocks);
    form->addRow(L("Earned:", "Has ganado:"), m_earned);
    form->addRow(L("Paid to:", "Se cobra en:"), m_address);

    QVBoxLayout* box = new QVBoxLayout(this);
    box->setContentsMargins(24, 20, 24, 20);
    box->setSpacing(16);
    box->addWidget(title);
    box->addWidget(intro);
    box->addLayout(controls);
    box->addLayout(form);
    box->addWidget(m_note);
    box->addStretch();

    connect(m_button, &QPushButton::clicked, this, &MiningPage::toggle);
    m_timer = new QTimer(this);
    connect(m_timer, &QTimer::timeout, this, &MiningPage::refresh);
    m_clock.start();
    refresh();
}

void MiningPage::setClientModel(ClientModel* model)
{
    m_client = model;
    if (model) {
        m_timer->start(2000);
        refresh();
    } else {
        m_timer->stop(); // the node is going away, and it stops the miner itself
    }
}

void MiningPage::setWalletModel(WalletModel* model) { m_wallet = model; }

QString MiningPage::address(QString& error)
{
    for (const interfaces::WalletAddress& entry : m_wallet->wallet().getAddresses()) {
        if (entry.is_mine && entry.name == LABEL) return QString::fromStdString(EncodeDestination(entry.dest));
    }
    CTxDestination dest;
    if (!m_wallet->wallet().getNewDestination(OutputType::BECH32, LABEL, dest)) {
        error = L("This wallet cannot create an address. If it is encrypted, unlock it in Settings and try again.",
                  "Esta cartera no puede crear una dirección. Si está cifrada, desbloquéala en Configuración y repite.");
        return "";
    }
    return QString::fromStdString(EncodeDestination(dest));
}

void MiningPage::toggle()
{
    if (GetSoloMinerInfo().threads > 0) {
        m_button->setEnabled(false);
        StopSoloMiner();
        m_button->setEnabled(true);
        refresh();
        return;
    }
    if (!m_client || !m_wallet || !m_client->node().context()) return;
    QString error;
    const QString addr = address(error);
    if (addr.isEmpty()) {
        QMessageBox::warning(this, tabText().remove('&'), error);
        return;
    }
    QSettings().setValue("nMiningThreads", m_threads->value());
    m_address->setText(addr);
    m_last_hashes = 0;
    m_speed = 0;
    m_clock.restart();
    StartSoloMiner(*m_client->node().context(), GetScriptForDestination(DecodeDestination(addr.toStdString())), m_threads->value());
    refresh();
}

void MiningPage::refresh()
{
    const SoloMinerInfo info = GetSoloMinerInfo();
    const bool running = info.threads > 0;
    m_threads->setEnabled(!running);
    m_button->setText(running ? L("Stop mining", "Parar") : L("Start mining", "Empezar a minar"));

    const double seconds = m_clock.elapsed() / 1000.0;
    if (running && seconds >= 1.5) {
        const double now = info.hashes >= m_last_hashes ? (info.hashes - m_last_hashes) / seconds : 0;
        m_speed = m_speed > 0 ? m_speed * 0.7 + now * 0.3 : now;
        m_last_hashes = info.hashes;
        m_clock.restart();
    }
    if (!running) m_speed = 0;

    m_status->setText(!running ? L("Stopped", "Parado")
                      : info.waiting ? L("Waiting for the network: no connections, or still synchronizing", "Esperando a la red: sin conexiones o todavía sincronizando")
                                     : L("Mining with %1 cores", "Minando con %1 núcleos").arg(info.threads));
    m_rate->setText(running && m_speed > 0 ? Speed(m_speed) : "-");
    m_blocks->setText(QString::number(info.blocks));
    const int unit = m_client && m_client->getOptionsModel() ? m_client->getOptionsModel()->getDisplayUnit() : BitcoinUnits::BTC;
    m_earned->setText(BitcoinUnits::formatWithUnit(unit, info.earned) + (info.blocks ? L(" (can be spent after 20 blocks)", " (se puede gastar tras 20 bloques)") : QString()));

    bool yespower = true;
    const double work = m_client && (running || isVisible()) ? GetSoloMinerWork(yespower) : 0;
    m_time->setText(running && m_speed > 0 && work > 0 ? L("%1 on average. It is luck, so it can take much less or much more", "%1 de media. Es cuestión de suerte: puede tardar mucho menos o mucho más").arg(Duration(work / m_speed)) : "-");
    m_note->setText(yespower ? QString() : L(
        "Until 3 January 2027, 18:00 UTC, the network still uses Scrypt and special machines take almost every block. From then on it changes by itself to yespower, made for processors. You can leave this running.",
        "Hasta el 3 de enero de 2027 a las 18:00 UTC (19:00 en España) la red sigue con Scrypt, y unas máquinas especiales se llevan casi todos los bloques. Después cambia sola a yespower, pensado para procesadores. Puedes dejar esto encendido."));
}
