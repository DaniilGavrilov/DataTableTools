#ifndef CSVPROCESSOR_H
#define CSVPROCESSOR_H

#include <QString>
#include <QStringList>
#include <QList>

struct CsvData {
    QStringList headers;
    QList<QStringList> rows;
    bool isValid;
    QString error;
};

class CsvProcessor
{
public:
    static CsvData parse(const QString &csvContent);
    static QString toCsv(const QStringList &headers, const QList<QStringList> &rows);

    static QStringList detectColumnTypes(const QList<QStringList> &rows, int sampleSize = 100);
    static QString guessType(const QString &value);
    static QString escapeCsvField(const QString &field);
};

#endif