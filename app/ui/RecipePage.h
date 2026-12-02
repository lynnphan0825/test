#pragma once

#include <QFrame>
#include <QLabel>
#include <QListWidget>

class RecipePage : public QFrame {
    Q_OBJECT

public:
    explicit RecipePage(QWidget* parent = nullptr);

    void retranslate();

private:
    QListWidget* recipeList_ = nullptr;
    QLabel* detailLabel_ = nullptr;
    QLabel* noEditNote_ = nullptr;
};
