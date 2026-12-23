/* Copyright 2013-2021 MultiMC Contributors
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#pragma once

#include <QCache>
#include <QPixmap>
#include <QStyledItemDelegate>

enum class InstanceViewMode {
    Cards,
    CompactList,
};

class ListViewDelegate : public QStyledItemDelegate {
    Q_OBJECT

   public:
    explicit ListViewDelegate(QObject* parent = 0);
    virtual ~ListViewDelegate() {}

    void setViewMode(InstanceViewMode mode);
    InstanceViewMode viewMode() const { return m_viewMode; }

    static QRect playButtonRect(const QRect& cardRect, InstanceViewMode mode = InstanceViewMode::Cards);
    static QRect serverButtonRect(const QRect& cardRect, InstanceViewMode mode = InstanceViewMode::Cards);

    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override;
    QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override;
    void updateEditorGeometry(QWidget* editor, const QStyleOptionViewItem& option, const QModelIndex& index) const override;
    QWidget* createEditor(QWidget* parent, const QStyleOptionViewItem& option, const QModelIndex& index) const override;

    void setEditorData(QWidget* editor, const QModelIndex& index) const override;
    void setModelData(QWidget* editor, QAbstractItemModel* model, const QModelIndex& index) const override;

   signals:
    void textChanged(QString before, QString after) const;

   private slots:
    void editingDone();

   private:
    InstanceViewMode m_viewMode = InstanceViewMode::Cards;
    mutable QCache<QString, QPixmap> m_coverCache{ 64 };
};
