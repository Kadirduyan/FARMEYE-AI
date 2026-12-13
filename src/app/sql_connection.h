#pragma once

#include <QSqlDatabase>
#include <QString>
#include <QThread>

namespace farmeye {

// Qt'de bir SQL bağlantısı yalnızca açıldığı thread'de kullanılabilir. Depolar arayüz thread'inde
// kurulup inference thread'inden yazıldığı için her thread kendi bağlantısını açar.
inline QSqlDatabase threadDatabase(const QString &baseName, const QString &path)
{
    const QString name = QStringLiteral("%1_%2").arg(baseName).arg(
        reinterpret_cast<quintptr>(QThread::currentThreadId()));
    if (QSqlDatabase::contains(name)) {
        return QSqlDatabase::database(name);
    }
    QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), name);
    db.setDatabaseName(path);
    db.open();
    return db;
}

} // namespace farmeye
