#ifndef MESSAGEPROTOCOL_H
#define MESSAGEPROTOCOL_H

#include <QString>


enum class MessageType {
    ListTables,
    ExportTable,
    LoadCsv,


    Success,
    Error,
    TableList,
    CsvData
};


enum class OperationStatus {
    Ok,
    DatabaseError,
    TableNotFound,
    InvalidData,
    ConnectionError,
    UnknownError
};

namespace MessageProtocol {

inline QString operationStatusToString(OperationStatus status) {
    switch (status) {
    case OperationStatus::Ok:              return "Операция выполнена успешно";
    case OperationStatus::DatabaseError:   return "Ошибка базы данных";
    case OperationStatus::TableNotFound:   return "Таблица не найдена";
    case OperationStatus::InvalidData:     return "Некорректные данные";
    case OperationStatus::ConnectionError: return "Ошибка подключения";
    case OperationStatus::UnknownError:    return "Неизвестная ошибка";
    default:                               return "Неизвестный статус";
    }
}

inline QString messageTypeToString(MessageType type) {
    switch (type) {
    case MessageType::ListTables:  return "ListTables";
    case MessageType::ExportTable: return "ExportTable";
    case MessageType::LoadCsv:     return "LoadCsv";
    case MessageType::Success:     return "Success";
    case MessageType::Error:       return "Error";
    case MessageType::TableList:   return "TableList";
    case MessageType::CsvData:     return "CsvData";
    default:                       return "Unknown";
    }
}
}

#endif // MESSAGEPROTOCOL_H