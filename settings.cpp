#include "settings.h"
#include <QMessageBox>
#include "ui_settings.h"

Settings::Settings(unsigned int boardsize, unsigned int countdown, unsigned int round, QWidget* parent)
    : QDialog(parent), boardsize(boardsize), countdown(countdown), round(round), ui(new Ui::Settings) {
    ui->setupUi(this);
    ui->BoardsizeEdit->setText(QString::number(boardsize));
    ui->CountdownEdit->setText(QString::number(countdown));
    ui->MaxroundEdit->setText(QString::number(round));
}

Settings::~Settings() {
    delete ui;
}

void Settings::on_Confirm_clicked() {
    bool ok1 = false, ok2 = false, ok3 = false;
    const unsigned int b = ui->BoardsizeEdit->text().toUInt(&ok1);
    const unsigned int c = ui->CountdownEdit->text().toUInt(&ok2);
    const unsigned int r = ui->MaxroundEdit->text().toUInt(&ok3);
    // Even sizes from 4 to 10: the loops need an even board, and the squares are named A1 to J10.
    if (!ok1 || b < 4 || b > 10 || b % 2 != 0) {
        QMessageBox::information(this, "Settings", "The board size must be an even number from 4 to 10.");
        return;
    }
    if (!ok2 || !ok3 || c == 0 || r == 0) {
        QMessageBox::information(this, "Settings", "The countdown and the no-capture limit must be positive whole numbers.");
        return;
    }
    boardsize = b;
    countdown = c;
    round = r;
    accept();
}
