#ifndef SETTINGS_H
#define SETTINGS_H

#include <QDialog>

namespace Ui {
class Settings;
}

/// Board size, seconds per move and the no-capture limit for a local game; starts from the
/// values in use (the protocol's defaults at first).
class Settings : public QDialog
{
    Q_OBJECT

public:
    explicit Settings(QWidget *parent = nullptr);
    ~Settings();
    unsigned int boardsize, countdown, round;

private slots:
    void on_Confirm_clicked();

private:
    Ui::Settings *ui;
};

#endif // SETTINGS_H
