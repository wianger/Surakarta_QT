#ifndef CHOOSE_H
#define CHOOSE_H

#include <QDialog>

namespace Ui {
class Choose;
}

/// The first window: a local game or an online one.
class Choose : public QDialog {
    Q_OBJECT

   public:
    explicit Choose(QWidget* parent = nullptr);
    ~Choose() override;

   private slots:
    void on_Local_clicked();

    void on_Net_clicked();

   private:
    Ui::Choose* ui;
};

#endif  // CHOOSE_H
