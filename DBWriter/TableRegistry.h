#ifndef TABLEREGISTRY_H
#define TABLEREGISTRY_H

#include <QString>
#include <QMap>
#include <functional>

enum class FieldType {
    Int64,
    String,
    Double,
    Bool
};

class TableRegistration
{
public:
    TableRegistration();
    /**
     * @brief Инициализация описания таблицы
     * @param tableName Имя создаваемой таблицы
     */
    void init(const QString &tableName);
    /**
     * @brief Добавление поля (колонки) в описание таблицы
     * @param columnName Имя колонки
     * @param type Тип данных колонки
     */
    void addField(const QString &columnName, FieldType type);
    /**
     * @brief Создание таблицы в БД, если она ещё не существует
     */
    void createIfNotExists();

private:
    QString m_tableName;
    QStringList m_columns;
    QList<QString> m_columnTypes;

    QString fieldTypeToSql(FieldType type);
};

class TableRegistry
{
public:
    static TableRegistry& instance();

    /**
     * @brief Регистрация функции-создателя таблицы
     * @param tableName Имя таблицы
     * @param creator Функция, создающая таблицу
     */
    void registerTable(const QString &tableName, std::function<void()> creator);
    /**
     * @brief Создание таблицы, если она зарегистрирована и ещё не существует
     * @param tableName Имя таблицы
     */
    void createTableIfNeeded(const QString &tableName);
    /**
     * @brief Проверка, зарегистрирована ли таблица
     * @param tableName Имя таблицы
     * @return true если таблица зарегистрирована
     */
    bool isTableRegistered(const QString &tableName) const;

private:
    QMap<QString, std::function<void()>> m_registry;
};

#endif