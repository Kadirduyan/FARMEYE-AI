#include "system_monitor.h"

#ifdef _WIN32
#  define WIN32_LEAN_AND_MEAN
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  include <winsock2.h>
#  include <ws2ipdef.h>
#  include <windows.h>
#  include <iphlpapi.h>
#  include <netioapi.h>
#else
#  include <QFile>
#endif

#include <QMetaType>
#include <QProcess>
#include <algorithm>

namespace farmeye {

namespace {

// Açılıştan beri ağ kartlarından geçen toplam bayt (gelen + giden)
quint64 totalNetBytes()
{
    quint64 total = 0;
#ifdef _WIN32
    PMIB_IF_TABLE2 table = nullptr;
    if (GetIfTable2(&table) == NO_ERROR) {
        for (ULONG i = 0; i < table->NumEntries; ++i) {
            const MIB_IF_ROW2 &row = table->Table[i];
            // Sanal bağdaştırıcılar aynı trafiği ikinci kez sayar; yalnız fiziksel kartlar
            if (row.InterfaceAndOperStatusFlags.HardwareInterface && row.OperStatus == IfOperStatusUp) {
                total += row.InOctets + row.OutOctets;
            }
        }
        FreeMibTable(table);
    }
#else
    QFile f(QStringLiteral("/proc/net/dev"));
    if (f.open(QIODevice::ReadOnly)) {
        for (const QByteArray &line : f.readAll().split('\n')) {
            const int colon = line.indexOf(':');
            if (colon < 0 || line.left(colon).trimmed() == "lo") {
                continue;
            }
            const QList<QByteArray> cols = line.mid(colon + 1).simplified().split(' ');
            if (cols.size() >= 9) {
                total += cols[0].toULongLong() + cols[8].toULongLong();
            }
        }
    }
#endif
    return total;
}

} // namespace

SystemMonitor::SystemMonitor(QObject *parent)
    : QObject(parent)
{
    qRegisterMetaType<farmeye::SystemStats>("farmeye::SystemStats");
}

void SystemMonitor::tick()
{
    SystemStats s;

#ifdef _WIN32
    FILETIME idleF, kernelF, userF;
    if (GetSystemTimes(&idleF, &kernelF, &userF)) {
        auto toU64 = [](const FILETIME &ft) -> quint64 {
            return (static_cast<quint64>(ft.dwHighDateTime) << 32) | ft.dwLowDateTime;
        };
        const quint64 idle = toU64(idleF);
        const quint64 kernel = toU64(kernelF);
        const quint64 user = toU64(userF);
        const quint64 total = kernel + user;
        if (m_hasPrev) {
            const quint64 dIdle = idle - m_prevIdle;
            const quint64 dTotal = total - m_prevTotal;
            if (dTotal > 0) {
                s.cpuPercent = (1.0 - static_cast<double>(dIdle) / static_cast<double>(dTotal)) * 100.0;
            }
        }
        m_prevIdle = idle;
        m_prevTotal = total;
        m_hasPrev = true;
    }

    MEMORYSTATUSEX mem{};
    mem.dwLength = sizeof(mem);
    if (GlobalMemoryStatusEx(&mem)) {
        s.ramPercent = static_cast<double>(mem.dwMemoryLoad);
    }
#else
    QFile stat(QStringLiteral("/proc/stat"));
    if (stat.open(QIODevice::ReadOnly)) {
        // cpu user nice system idle iowait irq softirq steal
        const QList<QByteArray> c = stat.readLine().simplified().split(' ');
        if (c.size() >= 9) {
            quint64 total = 0;
            for (int i = 1; i <= 8; ++i) {
                total += c[i].toULongLong();
            }
            const quint64 idle = c[4].toULongLong() + c[5].toULongLong();
            if (m_hasPrev && total > m_prevTotal && idle >= m_prevIdle) {
                s.cpuPercent = (1.0 - static_cast<double>(idle - m_prevIdle) / (total - m_prevTotal)) * 100.0;
            }
            m_prevIdle = idle;
            m_prevTotal = total;
            m_hasPrev = true;
        }
    }
#endif

    QProcess p;
    p.start("nvidia-smi",
            {"--query-gpu=utilization.gpu", "--format=csv,noheader,nounits"});
    if (p.waitForFinished(800)) {
        const QString out = QString::fromLocal8Bit(p.readAllStandardOutput()).trimmed();
        bool ok = false;
        const double g = out.section('\n', 0, 0).trimmed().toDouble(&ok);
        if (ok) {
            s.gpuPercent = g;
        }
    }

    const quint64 bytes = totalNetBytes();
    if (m_netTimer.isValid() && bytes >= m_prevNetBytes) {
        const double sec = (std::max)(0.001, m_netTimer.elapsed() / 1000.0);
        s.netMbps = (bytes - m_prevNetBytes) * 8.0 / 1e6 / sec;
    }
    m_prevNetBytes = bytes;
    m_netTimer.start();
    emit statsUpdated(s);
}

} // namespace farmeye
