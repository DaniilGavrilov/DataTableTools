#include "TableRegistry.h"
#include "DatabaseManager.h"
#include <QDebug>


TableRegistration::TableRegistration()
{
}

void TableRegistration::init(const QString &tableName)
{
    m_tableName = tableName;
    m_columns.clear();
    m_columnTypes.clear();
}

void TableRegistration::addField(const QString &columnName, FieldType type)
{
    m_columns.append(columnName);
    m_columnTypes.append(fieldTypeToSql(type));
}

void TableRegistration::createIfNotExists()
{
    if (!DatabaseManager::instance().tableExists(m_tableName)) {
        DatabaseManager::instance().createTable(m_tableName, m_columns, m_columnTypes);
    }
}

QString TableRegistration::fieldTypeToSql(FieldType type)
{
    switch (type) {
    case FieldType::Int64:  return "BIGINT";
    case FieldType::String: return "TEXT";
    case FieldType::Double: return "DOUBLE PRECISION";
    case FieldType::Bool:   return "BOOLEAN";
    default: return "TEXT";
    }
}


TableRegistry& TableRegistry::instance()
{
    static TableRegistry instance;
    return instance;
}

void TableRegistry::registerTable(const QString &tableName, std::function<void()> creator)
{
    m_registry[tableName] = creator;
}

void TableRegistry::createTableIfNeeded(const QString &tableName)
{
    if (DatabaseManager::instance().tableExists(tableName)) {
        return;
    }

    if (m_registry.contains(tableName)) {
        m_registry[tableName]();
    }
}

bool TableRegistry::isTableRegistered(const QString &tableName) const
{
    return m_registry.contains(tableName);
}

