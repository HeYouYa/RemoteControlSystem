#include "DatabaseUtils.h"
#include <QFile>
#include <QTextStream>
#include <QSqlQuery>
#include <QSqlError>
#include <QDebug>

namespace RCS {

bool DatabaseUtils::executeSqlFile(QSqlDatabase& database, const QString& filePath)
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        qCritical() << "无法打开SQL文件:" << filePath;
        return false;
    }
    
    QTextStream in(&file);
    QString sqlContent = in.readAll();
    file.close();
    
    qDebug() << "读取SQL文件，大小:" << sqlContent.size() << "字节";
    
    // 预处理：逐行处理，移除注释
    QStringList lines = sqlContent.split('\n');
    QStringList cleanedLines;
    
    for (const QString& line : lines) {
        QString trimmedLine = line.trimmed();
        // 跳过注释行，保留其他所有行（包括空行）
        if (!trimmedLine.startsWith("--")) {
            cleanedLines.append(line);
        }
    }
    
    QString cleanedSql = cleanedLines.join('\n');
    
    // 使用状态机来分割SQL语句
    QStringList sqlStatements;
    QString currentStatement;
    int beginEndBalance = 0; // BEGIN和END的平衡计数
    
    // 逐字符解析
    int i = 0;
    while (i < cleanedSql.length()) {
        QChar ch = cleanedSql[i];
        currentStatement += ch;
        
        // 检测关键字（使用词边界检查）
        if (i >= 4) {
            QString last5 = cleanedSql.mid(i-4, 5).toUpper();
            if (last5 == "BEGIN") {
                // 检查前后是否是词边界
                bool before = (i == 4 || !cleanedSql[i-5].isLetterOrNumber());
                bool after = (i+1 >= cleanedSql.length() || !cleanedSql[i+1].isLetterOrNumber());
                if (before && after) {
                    beginEndBalance++;
                }
            }
        }
        
        if (i >= 2) {
            QString last3 = cleanedSql.mid(i-2, 3).toUpper();
            if (last3 == "END") {
                // 检查前后是否是词边界（更严格）
                QChar before = (i >= 3) ? cleanedSql[i-3] : QChar(' ');
                QChar after = (i+1 < cleanedSql.length()) ? cleanedSql[i+1] : QChar(' ');
                
                bool beforeOk = (i == 2) || (!before.isLetterOrNumber() && before != '_');
                // END必须后面是分号、空格、换行符，不能是括号（排除CASE...END）
                bool afterOk = (i+1 >= cleanedSql.length()) || 
                               (after == ';' || after == ' ' || after == '\n' || after == '\r' || after == '\t');
                
                if (beforeOk && afterOk) {
                    beginEndBalance--;
                }
            }
        }
        
        // 遇到分号
        if (ch == ';') {
            // BEGIN和END平衡时，语句完整
            if (beginEndBalance == 0) {
                QString stmt = currentStatement.trimmed();
                if (!stmt.isEmpty()) {
                    sqlStatements.append(stmt);
                }
                currentStatement.clear();
            }
        }
        
        i++;
    }
    
    // 如果还有未完成的语句
    QString remaining = currentStatement.trimmed();
    if (!remaining.isEmpty()) {
        qWarning() << "还有未完成的SQL语句:" << remaining.left(100);
        sqlStatements.append(remaining);
    }
    
    qInfo() << "SQL文件分割完成，共" << sqlStatements.size() << "条语句";
    
    QSqlQuery query(database);
    database.transaction();
    
    int executedCount = 0;
    for (const QString& sql : sqlStatements) {
        QString trimmedSql = sql.trimmed();
        
        // 跳过空语句
        if (trimmedSql.isEmpty()) {
            continue;
        }
        
        if (!query.exec(trimmedSql)) {
            qCritical() << "执行SQL失败:" << query.lastError().text();
            qCritical() << "SQL语句:" << trimmedSql.left(200);
            database.rollback();
            return false;
        }
        
        executedCount++;
    }
    
    if (!database.commit()) {
        qCritical() << "提交事务失败:" << database.lastError().text();
        database.rollback();
        return false;
    }
    
    qInfo() << "SQL文件执行成功:" << filePath << "，执行了" << executedCount << "条语句";
    return true;
}

bool DatabaseUtils::tableExists(QSqlDatabase& database, const QString& tableName)
{
    QSqlQuery query(database);
    query.prepare("SELECT name FROM sqlite_master WHERE type='table' AND name=?");
    query.addBindValue(tableName);
    
    if (!query.exec()) {
        qWarning() << "检查表是否存在失败:" << query.lastError().text();
        return false;
    }
    
    return query.next();
}

int DatabaseUtils::getDatabaseVersion(QSqlDatabase& database)
{
    // 检查版本表是否存在
    if (!tableExists(database, "db_version")) {
        return 0;
    }
    
    QSqlQuery query(database);
    query.exec("SELECT version FROM db_version ORDER BY id DESC LIMIT 1");
    
    if (query.next()) {
        return query.value(0).toInt();
    }
    
    return 0;
}

bool DatabaseUtils::setDatabaseVersion(QSqlDatabase& database, int version)
{
    QSqlQuery query(database);
    
    // 创建版本表（如果不存在）
    query.exec(R"(
        CREATE TABLE IF NOT EXISTS db_version (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            version INTEGER NOT NULL,
            updated_at TEXT NOT NULL DEFAULT (datetime('now'))
        )
    )");
    
    // 插入版本记录
    query.prepare("INSERT INTO db_version (version) VALUES (?)");
    query.addBindValue(version);
    
    if (!query.exec()) {
        qWarning() << "设置数据库版本失败:" << query.lastError().text();
        return false;
    }
    
    return true;
}

} // namespace RCS

