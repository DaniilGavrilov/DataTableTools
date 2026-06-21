#ifndef PROTOCOL_H
#define PROTOCOL_H

#include <QString>

enum class MessageType : quint8 {
    ListTables = 1,
    Export = 2,
    Load = 3,
    Success = 4,
    Error = 5,
    TablesList = 6,
    CsvData = 7
};

struct Message {
    MessageType type;
    QByteArray data;
};

#endif