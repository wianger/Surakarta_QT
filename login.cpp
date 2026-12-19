#include "login.h"
#include <QMessageBox>
#include <QRegularExpression>
#include "mainwindow.h"
#include "ui_login.h"

Login::Login(QWidget* parent)
    : QDialog(parent), ui(new Ui::Login) {
    ui->setupUi(this);
}

Login::~Login() {
    delete ui;
}

void Login::on_Confirm_clicked() {
    static const QRegularExpression name("^[A-Za-z0-9_]+$");
    const QString user = ui->UsernameEdit->text(), player = ui->PlayerEdit->text(), room = ui->RoomEdit->text(),
                  port = ui->PortEdit->text(), ip = ui->IPEdit->text();
    bool room_ok = false, port_ok = false;
    const unsigned int room_number = room.toUInt(&room_ok), port_number = port.toUInt(&port_ok);
    QString problem;
    if (!name.match(user).hasMatch())
        problem = "The user name may only have letters, digits and underscores.";
    else if (!player.isEmpty() && player != "BLACK" && player != "WHITE")
        problem = "The colour is BLACK, WHITE, or empty to let the server choose.";
    else if (!room_ok || room_number > 255)
        problem = "The room is a whole number from 0 to 255.";
    else if (!port_ok || port_number == 0 || port_number > 65535)
        problem = "The port is a whole number from 1 to 65535.";
    else if (ip.isEmpty())
        problem = "Enter the server's address.";
    if (!problem.isEmpty()) {
        QMessageBox::information(this, "Online game", problem);
        return;
    }
    accept();
    // Online games use the protocol's board, time and limit: no settings to choose.
    auto* w = new MainWindow;
    w->setAttribute(Qt::WA_DeleteOnClose);
    w->SetNetInfo(user, player, room, port, ip);
    w->SetNet(true);
    w->connectToServer();
    w->show();
}
