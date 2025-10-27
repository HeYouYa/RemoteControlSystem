#ifndef RCS_DATABASE_UTILS_H
#define RCS_DATABASE_UTILS_H

#include <QString>
#include <QSqlDatabase>

namespace RCS {

/**
 * @brief 数据库工具类
 * 
 * 提供通用的数据库操作辅助方法
 */
class DatabaseUtils
{
public:
    /**
     * @brief 执行SQL文件
     * @param database 数据库连接
     * @param filePath SQL文件路径
     * @return 成功返回true
     */
    static bool executeSqlFile(QSqlDatabase& database, const QString& filePath);
    
    /**
     * @brief 检查表是否存在
     * @param database 数据库连接
     * @param tableName 表名
     * @return 存在返回true
     */
    static bool tableExists(QSqlDatabase& database, const QString& tableName);
    
    /**
     * @brief 获取数据库版本
     * @param database 数据库连接
     * @return 版本号（如果没有版本表则返回0）
     */
    static int getDatabaseVersion(QSqlDatabase& database);
    
    /**
     * @brief 设置数据库版本
     * @param database 数据库连接
     * @param version 版本号
     * @return 成功返回true
     */
    static bool setDatabaseVersion(QSqlDatabase& database, int version);
};

} // namespace RCS

#endif // RCS_DATABASE_UTILS_H

