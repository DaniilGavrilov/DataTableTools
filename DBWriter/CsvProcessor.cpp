#include "CsvProcessor.h"

CsvData CsvProcessor::parse(const QString &csvContent)
{
    CsvData result;
    result.isValid = false;

    QStringList lines = csvContent.split('\n', Qt::SkipEmptyParts);
    if (lines.isEmpty()) {
        result.error = "Empty CSV";
        return result;
    }

    result.headers = lines[0].split(',');
    for (QString &h : result.headers) {
        h = h.trimmed();
        if (h.startsWith('"') && h.endsWith('"')) {
            h = h.mid(1, h.length() - 2);
            h.replace("\"\"", "\"");
        }
    }

    for (int i = 1; i < lines.size(); ++i) {
        QStringList fields = lines[i].split(',');
        for (QString &f : fields) {
            f = f.trimmed();
            if (f.startsWith('"') && f.endsWith('"')) {
                f = f.mid(1, f.length() - 2);
                f.replace("\"\"", "\"");
            }
        }
        if (fields.size() == result.headers.size()) {
            result.rows.append(fields);
        }
    }

    result.isValid = true;
    return result;
}

QString CsvProcessor::escapeCsvField(const QString &field)
{
    QString result = field;
    bool needQuotes = result.contains(',') || result.contains('"') || result.contains('\n') || result.contains('\r');

    if (needQuotes) {
        result.replace("\"", "\"\"");
        result = QString("\"%1\"").arg(result);
    }

    return result;
}

QString CsvProcessor::toCsv(const QStringList &headers, const QList<QStringList> &rows)
{
    QStringList lines;

    QStringList escapedHeaders;
    for (const QString &header : headers) {
        escapedHeaders.append(escapeCsvField(header));
    }
    lines.append(escapedHeaders.join(','));

    for (const QStringList &row : rows) {
        QStringList escapedRow;
        for (const QString &field : row) {
            escapedRow.append(escapeCsvField(field));
        }
        lines.append(escapedRow.join(','));
    }

    return lines.join('\n');
}

QStringList CsvProcessor::detectColumnTypes(const QList<QStringList> &rows, int sampleSize)
{
    if (rows.isEmpty()) return QStringList();

    int colCount = rows[0].size();
    QStringList types;

    for (int col = 0; col < colCount; ++col) {
        QString type = "TEXT";
        bool isInt = true;
        bool isDouble = true;

        int samples = qMin(sampleSize, rows.size());
        for (int row = 0; row < samples; ++row) {
            QString val = rows[row][col].trimmed();
            if (val.isEmpty()) continue;

            bool ok;
            val.toLongLong(&ok);
            if (!ok) isInt = false;

            val.toDouble(&ok);
            if (!ok) isDouble = false;
        }

        if (isInt) type = "BIGINT";
        else if (isDouble) type = "DOUBLE PRECISION";
        else type = "TEXT";

        types.append(type);
    }

    return types;
}

QString CsvProcessor::guessType(const QString &value)
{
    bool ok;
    value.toLongLong(&ok);
    if (ok) return "BIGINT";

    value.toDouble(&ok);
    if (ok) return "DOUBLE PRECISION";

    return "TEXT";
}