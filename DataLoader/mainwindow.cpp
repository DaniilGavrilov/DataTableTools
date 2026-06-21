#include "mainwindow.h"
#include "ui_mainwindow.h"
#include <QMessageBox>
#include <QFileDialog>
#include <QFile>
#include <QTextStream>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QFileInfo>
#include <QDebug>
#include <QLocalSocket>
#include <QRegularExpression>
#include <QTableWidgetItem>
#include <QHeaderView>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
    , m_socket(new QLocalSocket(this))
{
    ui->setupUi(this);
    setWindowTitle("DataLoader");

    ui->previewTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    ui->previewTable->setAlternatingRowColors(true);
    ui->previewTable->setSelectionMode(QAbstractItemView::ExtendedSelection);
    ui->previewTable->setSelectionBehavior(QAbstractItemView::SelectItems);
    ui->previewTable->horizontalHeader()->setStretchLastSection(true);
    ui->previewTable->verticalHeader()->setVisible(true);

    connect(m_socket, &QLocalSocket::connected, this, &MainWindow::onConnected);
    connect(m_socket, &QLocalSocket::disconnected, this, &MainWindow::onDisconnected);
    connect(m_socket, &QLocalSocket::readyRead, this, &MainWindow::onReadyRead);
    connect(m_socket, &QLocalSocket::errorOccurred, this, &MainWindow::onError);

    setConnectedState(false);
    ui->tableComboBox->setEditable(true);
}

MainWindow::~MainWindow()
{
    delete ui;
}

void MainWindow::on_connectBtn_clicked()
{
    if (m_socket->state() == QLocalSocket::ConnectedState) {
        disconnectFromServer();
    } else {
        QString host = ui->hostEdit->text().trimmed();
        quint16 port = ui->portEdit->text().toUShort();
        if (host.isEmpty()) host = "localhost";
        if (port == 0) port = 50000;

        connectToServer(host, port);
    }
}

void MainWindow::on_refreshTablesBtn_clicked()
{
    if (m_socket->state() != QLocalSocket::ConnectedState) {
        showWarning("Нет подключения к серверу");
        return;
    }
    requestTableList();
}

void MainWindow::on_exportBtn_clicked()
{
    QString tableName = ui->tableComboBox->currentText().trimmed();
    if (tableName.isEmpty()) {
        showWarning("Выберите или введите имя таблицы для экспорта");
        return;
    }

    if (m_socket->state() != QLocalSocket::ConnectedState) {
        showWarning("Нет подключения к серверу");
        return;
    }

    clearCsvData();
    exportTable(tableName);
}

void MainWindow::on_loadFileBtn_clicked()
{
    QString fileName = QFileDialog::getOpenFileName(this, "Выберите CSV файл", "", "CSV файлы (*.csv)");
    if (fileName.isEmpty()) return;

    QFile file(fileName);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        showError("Не удалось открыть файл: " + fileName);
        return;
    }

    QString csvContent = QString::fromUtf8(file.readAll());
    file.close();

    QStringList lines = csvContent.split('\n', Qt::SkipEmptyParts);
    if (lines.isEmpty()) {
        showError("Файл пуст или не содержит данных");
        clearCsvData();
        return;
    }

    QStringList headers = lines[0].trimmed().split(';');
    for (QString &h : headers) {
        h = h.trimmed();
    }

    if (headers.isEmpty()) {
        showError("Не удалось найти заголовки в CSV файле");
        clearCsvData();
        return;
    }

    QList<QStringList> rows;
    for (int i = 1; i < lines.size(); i++) {
        QStringList fields = lines[i].trimmed().split(';');
        if (fields.size() == headers.size()) {
            rows.append(fields);
        }
    }

    if (rows.isEmpty()) {
        showError("Файл не содержит данных");
        clearCsvData();
        return;
    }

    m_currentCsvData = csvContent;
    displayCsvInTable(csvContent);
    ui->saveBtn->setEnabled(true);

    QString tableName = QFileInfo(fileName).baseName();
    tableName.replace(QRegularExpression("[^a-zA-Z0-9_]"), "_");

    ui->tableComboBox->setCurrentText(tableName);

    loadCsvToDb(tableName, headers, rows);
}

void MainWindow::on_saveBtn_clicked()
{
    if (m_currentCsvData.isEmpty()) {
        showWarning("Нет данных для сохранения");
        return;
    }

    QString fileName = QFileDialog::getSaveFileName(this, "Сохранить CSV", "export.csv", "CSV файлы (*.csv)");
    if (!fileName.isEmpty()) {
        saveCsvToFile(fileName);
    }
}

void MainWindow::connectToServer(const QString &host, quint16 port)
{
    QString serverName = QString("tcp_%1_%2").arg(host).arg(port);
    m_socket->connectToServer(serverName);
    ui->statusLabel->setText("Подключение...");
}

void MainWindow::disconnectFromServer()
{
    m_socket->disconnectFromServer();
}

void MainWindow::requestTableList()
{
    QJsonObject request;
    sendMessage(MessageType::ListTables, QJsonDocument(request).toJson());
}

void MainWindow::exportTable(const QString &tableName)
{
    QJsonObject request;
    request["table"] = tableName;
    sendMessage(MessageType::ExportTable, QJsonDocument(request).toJson());
}

void MainWindow::loadCsvToDb(const QString &tableName, const QStringList &columns,
                             const QList<QStringList> &rows)
{
    if (m_socket->state() != QLocalSocket::ConnectedState) {
        showError("Нет подключения к серверу.\nCSV файл загружен в предпросмотр, но не отправлен в БД.");
        return;
    }

    QJsonObject request;
    request["table"] = tableName;
    QJsonArray colsArray;
    for (const QString &col : columns) {
        colsArray.append(col);
    }
    request["columns"] = colsArray;

    QJsonArray rowsArray;
    for (const QStringList &row : rows) {
        QJsonArray rowArray;
        for (const QString &val : row) {
            rowArray.append(val);
        }
        rowsArray.append(rowArray);
    }
    request["rows"] = rowsArray;

    sendMessage(MessageType::LoadCsv, QJsonDocument(request).toJson());
}

void MainWindow::saveCsvToFile(const QString &fileName)
{
    QFile file(fileName);
    if (file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        file.write(m_currentCsvData.toUtf8());
        file.close();
        showSuccess("Файл успешно сохранён: " + fileName);
    } else {
        showError("Не удалось сохранить файл: " + fileName);
    }
}

void MainWindow::onConnected()
{
    setConnectedState(true);
    requestTableList();
    showSuccess("Подключение к серверу установлено");
}

void MainWindow::onDisconnected()
{
    setConnectedState(false);
    clearCsvData();
    showWarning("Соединение с сервером разорвано");
}

void MainWindow::onReadyRead()
{
    m_buffer.append(m_socket->readAll());

    while (m_buffer.size() >= 8) {
        qint32 typeInt;
        memcpy(&typeInt, m_buffer.constData(), 4);
        MessageType type = static_cast<MessageType>(typeInt);

        quint32 msgSize;
        memcpy(&msgSize, m_buffer.constData() + 4, 4);

        if (m_buffer.size() < static_cast<int>(8 + msgSize)) break;

        QByteArray jsonData = m_buffer.mid(8, msgSize);
        m_buffer.remove(0, 8 + msgSize);

        QJsonDocument doc = QJsonDocument::fromJson(jsonData);
        if (!doc.isObject()) continue;

        QJsonObject obj = doc.object();
        processResponse(type, obj);
    }
}

void MainWindow::processResponse(MessageType type, const QJsonObject &obj)
{
    switch (type) {
    case MessageType::TableList:
        if (obj.contains("tables") && obj["tables"].isArray()) {
            QJsonArray tables = obj["tables"].toArray();
            ui->tableComboBox->clear();
            m_tableList.clear();
            for (const QJsonValue &val : tables) {
                QString name = val.toString();
                ui->tableComboBox->addItem(name);
                m_tableList.append(name);
            }
        }
        break;

    case MessageType::CsvData:
        if (obj.contains("csv_data")) {
            m_currentCsvData = obj["csv_data"].toString();
            displayCsvInTable(m_currentCsvData);
            ui->saveBtn->setEnabled(true);
            showSuccess(QString("Таблица '%1' успешно экспортирована").arg(obj["table"].toString()));
        }
        break;

    case MessageType::Success:
        if (obj.contains("message")) {
            showSuccess(obj["message"].toString());
        }
        clearCsvData();
        requestTableList();
        break;

    case MessageType::Error:
        {
            QString errorMsg = obj["error"].toString("Неизвестная ошибка сервера");
            if (obj.contains("details") && !obj["details"].toString().isEmpty()) {
                errorMsg += "\n\n" + obj["details"].toString();
            }
            if (obj.contains("status")) {
                OperationStatus status = static_cast<OperationStatus>(obj["status"].toInt());
                errorMsg += "\nКод: " + MessageProtocol::operationStatusToString(status);
            }
            showError(errorMsg);
        }
        break;

    default:
        qDebug() << "Неизвестный тип ответа:" << static_cast<int>(type);
        break;
    }
}

void MainWindow::displayCsvInTable(const QString &csvContent)
{
    QStringList lines = csvContent.split('\n', Qt::SkipEmptyParts);
    if (lines.isEmpty()) {
        ui->previewTable->clear();
        ui->previewTable->setRowCount(0);
        ui->previewTable->setColumnCount(0);
        return;
    }

    QStringList headers = lines[0].split(';');

    ui->previewTable->clear();
    ui->previewTable->setColumnCount(headers.size());
    ui->previewTable->setHorizontalHeaderLabels(headers);
    ui->previewTable->setRowCount(lines.size() - 1);

    for (int i = 1; i < lines.size(); i++) {
        QStringList fields = lines[i].split(';');
        for (int j = 0; j < fields.size() && j < headers.size(); j++) {
            QTableWidgetItem *item = new QTableWidgetItem(fields[j].trimmed());
            item->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);
            ui->previewTable->setItem(i - 1, j, item);
        }
    }

    ui->previewTable->resizeColumnsToContents();

    if (headers.size() <= 5) {
        ui->previewTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    }
}

void MainWindow::onError(QLocalSocket::LocalSocketError error)
{
    Q_UNUSED(error)
    showError("Ошибка подключения: " + m_socket->errorString());
    setConnectedState(false);
}

void MainWindow::sendMessage(MessageType type, const QByteArray &data)
{
    if (m_socket->state() != QLocalSocket::ConnectedState) {
        showWarning("Нет подключения к серверу");
        return;
    }

    QByteArray message;
    qint32 typeInt = static_cast<qint32>(type);
    message.append(reinterpret_cast<const char*>(&typeInt), sizeof(qint32));

    quint32 size = data.size();
    message.append(reinterpret_cast<const char*>(&size), sizeof(quint32));
    message.append(data);

    m_socket->write(message);

    qDebug() << "Sent message:" << MessageProtocol::messageTypeToString(type);
}

void MainWindow::setConnectedState(bool state)
{
    if (state) {
        ui->statusLabel->setText("Подключено");
        ui->statusLabel->setStyleSheet("color: green; font-weight: bold;");
        ui->connectBtn->setText("Отключиться");
        ui->exportBtn->setEnabled(true);
        ui->loadFileBtn->setEnabled(true);
        ui->refreshTablesBtn->setEnabled(true);
        ui->tableComboBox->setEnabled(true);
    } else {
        ui->statusLabel->setText("Отключено");
        ui->statusLabel->setStyleSheet("color: red; font-weight: bold;");
        ui->connectBtn->setText("Подключиться");
        ui->exportBtn->setEnabled(false);
        ui->loadFileBtn->setEnabled(false);
        ui->saveBtn->setEnabled(false);
        ui->refreshTablesBtn->setEnabled(false);
        ui->tableComboBox->setEnabled(false);
        ui->tableComboBox->clear();
    }
}

void MainWindow::clearCsvData()
{
    m_currentCsvData.clear();
    ui->previewTable->clear();
    ui->previewTable->setRowCount(0);
    ui->previewTable->setColumnCount(0);
    ui->saveBtn->setEnabled(false);
}

void MainWindow::showError(const QString &message)
{
    QMessageBox::critical(this, "Ошибка", message);
}

void MainWindow::showSuccess(const QString &message)
{
    QMessageBox::information(this, "Успешно", message);
}

void MainWindow::showWarning(const QString &message)
{
    QMessageBox::warning(this, "Предупреждение", message);
}