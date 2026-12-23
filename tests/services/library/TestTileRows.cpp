/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include <memory>

#include <QAbstractItemModelTester>
#include <QSignalSpy>
#include <QStandardItemModel>
#include <QStringListModel>
#include <QTest>

#include "TileRows.hpp"

namespace photobook::library
{

namespace
{

constexpr int nameRole = Qt::UserRole + 1;
constexpr int groupRole = Qt::UserRole + 2;

// Items "a0", "a1", … with the groups given, one each
std::unique_ptr<QStandardItemModel> itemsIn(const QStringList& groups, bool withGroupRole = true)
{
    auto model = std::make_unique<QStandardItemModel>();
    QHash<int, QByteArray> roles{{nameRole, "name"}};
    if (withGroupRole)
    {
        roles.insert(groupRole, "group");
    }

    model->setItemRoleNames(roles);
    for (qsizetype row = 0; row < groups.size(); ++row)
    {
        auto* item = new QStandardItem();
        item->setData(QStringLiteral("a%1").arg(row), nameRole);
        item->setData(groups.at(row), groupRole);
        model->appendRow(item);
    }

    return model;
}

QStandardItem* itemNamed(const QString& name, const QString& group)
{
    auto* item = new QStandardItem();
    item->setData(name, nameRole);
    item->setData(group, groupRole);
    return item;
}

TileRows::CellKind kindAt(const TileRows& rows, int row, int column)
{
    return static_cast<TileRows::CellKind>(rows.index(row, column).data(TileRows::CellKindRole).toInt());
}

// Each row as text: "# heading", or the names of its tiles with "-" for an empty cell
QStringList shown(const TileRows& rows)
{
    QStringList lines;
    for (int row = 0; row < rows.rowCount(); ++row)
    {
        if (kindAt(rows, row, 0) == TileRows::CellKind::Heading)
        {
            lines.append(QStringLiteral("# ") + rows.index(row, 0).data(TileRows::HeadingRole).toString());
            continue;
        }

        QStringList cells;
        for (int column = 0; column < rows.columnCount(); ++column)
        {
            cells.append(kindAt(rows, row, column) == TileRows::CellKind::Tile
                             ? rows.index(row, column).data(nameRole).toString()
                             : QStringLiteral("-"));
        }

        lines.append(cells.join(u' '));
    }

    return lines;
}

}  // namespace

class TestTileRows : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void hasNoRowsWithoutASource();
    void fillsRowsWithoutGroups();
    void startsEachGroupWithItsHeading();
    void startsAGroupWithoutANameWithoutAHeading();
    void givesTheSourcesRolesAndItsOwn();
    void mapsTilesToCellsAndBack();
    void laysOutAgainForOtherColumns();
    void addsAPageWithoutTouchingTheRowsBefore();
    void showsAnItemRemovedInTheMiddle();
    void forwardsDataChangesToTheTilesCells();
    void laysOutAgainWhenAnItemsGroupChanges();
    void followsAResetOfTheSource();
    void emptiesWhenTheSourceGoes();
    void removesTheRowOfTheLastItem();
    void laysOutAgainForAChangeOfAnyRole();
    void followsOnlyItsSource();
    void followsASortOfTheSource();
    void followsAMoveInTheSource();
    void findsTheGroupsOfASourceThatHadNoRoles();
};

void TestTileRows::hasNoRowsWithoutASource()
{
    TileRows rows;
    const QAbstractItemModelTester tester(&rows, QAbstractItemModelTester::FailureReportingMode::QtTest);

    QCOMPARE(rows.rowCount(), 0);
    QCOMPARE(rows.columnCount(), 1);
    QCOMPARE(rows.cellOf(0), QPoint(-1, -1));
    QCOMPARE(rows.headingAt(0), QString());
}

void TestTileRows::fillsRowsWithoutGroups()
{
    const auto source = itemsIn({{}, {}, {}, {}, {}, {}, {}}, false);
    TileRows rows;
    const QAbstractItemModelTester tester(&rows, QAbstractItemModelTester::FailureReportingMode::QtTest);
    rows.setColumns(3);
    rows.setSourceModel(source.get());

    QCOMPARE(shown(rows),
             QStringList({QStringLiteral("a0 a1 a2"), QStringLiteral("a3 a4 a5"), QStringLiteral("a6 - -")}));
    QVERIFY(!rows.isHeading(0));
    QCOMPARE(rows.index(2, 1).data(TileRows::SourceRowRole), QVariant(-1));
}

void TestTileRows::startsEachGroupWithItsHeading()
{
    const auto source = itemsIn({QStringLiteral("2024"),
                                 QStringLiteral("2024"),
                                 QStringLiteral("2024"),
                                 QStringLiteral("2024"),
                                 QStringLiteral("2023"),
                                 QStringLiteral("2023")});
    TileRows rows;
    const QAbstractItemModelTester tester(&rows, QAbstractItemModelTester::FailureReportingMode::QtTest);
    rows.setColumns(3);
    rows.setSourceModel(source.get());

    QCOMPARE(shown(rows),
             QStringList({QStringLiteral("# 2024"),
                          QStringLiteral("a0 a1 a2"),
                          QStringLiteral("a3 - -"),
                          QStringLiteral("# 2023"),
                          QStringLiteral("a4 a5 -")}));
    QVERIFY(rows.isHeading(0));
    QVERIFY(rows.isHeading(3));
    QVERIFY(!rows.isHeading(4));
    QVERIFY(!rows.isHeading(5));
    QCOMPARE(kindAt(rows, 0, 1), TileRows::CellKind::Empty);
    QCOMPARE(rows.index(0, 1).data(TileRows::HeadingRole).toString(), QString());
    QCOMPARE(rows.index(0, 0).data(TileRows::SourceRowRole), QVariant(-1));
    QCOMPARE(rows.headingAt(2), QStringLiteral("2024"));
    QCOMPARE(rows.headingAt(3), QStringLiteral("2023"));
    QCOMPARE(rows.headingAt(4), QStringLiteral("2023"));
    QCOMPARE(rows.headingAt(5), QString());
    QCOMPARE(rows.headingsBefore(0), 0);
    QCOMPARE(rows.headingsBefore(3), 1);
    QCOMPARE(rows.headingsBefore(4), 2);
    QCOMPARE(rows.headingsBefore(9), 2);
    QCOMPARE(rows.nextHeading(0), 3);
    QCOMPARE(rows.nextHeading(-1), 0);
    QCOMPARE(rows.nextHeading(3), -1);
}

void TestTileRows::startsAGroupWithoutANameWithoutAHeading()
{
    const auto source = itemsIn({QStringLiteral("comic"), QStringLiteral("comic"), {}, {}});
    TileRows rows;
    const QAbstractItemModelTester tester(&rows, QAbstractItemModelTester::FailureReportingMode::QtTest);
    rows.setColumns(3);
    rows.setSourceModel(source.get());

    QCOMPARE(shown(rows),
             QStringList({QStringLiteral("# comic"), QStringLiteral("a0 a1 -"), QStringLiteral("a2 a3 -")}));
    QCOMPARE(rows.headingAt(2), QString());
}

void TestTileRows::givesTheSourcesRolesAndItsOwn()
{
    const auto source = itemsIn({QStringLiteral("2024")});
    TileRows rows;
    const QAbstractItemModelTester tester(&rows, QAbstractItemModelTester::FailureReportingMode::QtTest);
    rows.setSourceModel(source.get());

    const QHash<int, QByteArray> names = rows.roleNames();
    QCOMPARE(names.value(nameRole), QByteArray("name"));
    QCOMPARE(names.value(groupRole), QByteArray("group"));
    QCOMPARE(names.value(TileRows::CellKindRole), QByteArray("cellKind"));
    QCOMPARE(names.value(TileRows::SourceRowRole), QByteArray("sourceRow"));
    QCOMPARE(names.value(TileRows::HeadingRole), QByteArray("heading"));
    QCOMPARE(rows.index(1, 0).data(nameRole).toString(), QStringLiteral("a0"));
    QCOMPARE(rows.index(0, 0).data(nameRole), QVariant());  // the heading's
}

void TestTileRows::mapsTilesToCellsAndBack()
{
    const auto source =
        itemsIn({QStringLiteral("2024"), QStringLiteral("2024"), QStringLiteral("2024"), QStringLiteral("2023")});
    TileRows rows;
    const QAbstractItemModelTester tester(&rows, QAbstractItemModelTester::FailureReportingMode::QtTest);
    rows.setColumns(2);
    rows.setSourceModel(source.get());

    QCOMPARE(rows.cellOf(0), QPoint(0, 1));
    QCOMPARE(rows.cellOf(2), QPoint(0, 2));
    QCOMPARE(rows.cellOf(3), QPoint(0, 4));
    QCOMPARE(rows.cellOf(4), QPoint(-1, -1));
    QCOMPARE(rows.sourceRowAt(2, 0), 2);
    QCOMPARE(rows.sourceRowAt(4, 0), 3);
    QCOMPARE(rows.sourceRowAt(0, 0), -1);  // a heading
    QCOMPARE(rows.sourceRowAt(2, 1), -1);  // empty
    QCOMPARE(rows.sourceRowAt(5, 0), -1);  // past the last row
    QCOMPARE(rows.index(4, 0).data(TileRows::SourceRowRole), QVariant(3));
}

void TestTileRows::laysOutAgainForOtherColumns()
{
    const auto source = itemsIn({{}, {}, {}, {}}, false);
    TileRows rows;
    const QAbstractItemModelTester tester(&rows, QAbstractItemModelTester::FailureReportingMode::QtTest);
    rows.setSourceModel(source.get());
    QSignalSpy reset(&rows, &TileRows::modelReset);
    QSignalSpy columnsChanged(&rows, &TileRows::columnsChanged);

    rows.setColumns(2);
    rows.setColumns(2);
    const QStringList twoColumns = shown(rows);
    rows.setColumns(0);

    QCOMPARE(reset.size(), 2);
    QCOMPARE(columnsChanged.size(), 2);
    QCOMPARE(twoColumns, QStringList({QStringLiteral("a0 a1"), QStringLiteral("a2 a3")}));
    QCOMPARE(rows.columns(), 1);  // at least one
    QCOMPARE(rows.columnCount(), 1);
}

// The last row was partly filled: it goes and comes again with the new tiles.
void TestTileRows::addsAPageWithoutTouchingTheRowsBefore()
{
    const auto source =
        itemsIn({QStringLiteral("2024"), QStringLiteral("2024"), QStringLiteral("2024"), QStringLiteral("2024")});
    TileRows rows;
    const QAbstractItemModelTester tester(&rows, QAbstractItemModelTester::FailureReportingMode::QtTest);
    rows.setColumns(3);
    rows.setSourceModel(source.get());
    QSignalSpy removed(&rows, &TileRows::rowsRemoved);
    QSignalSpy inserted(&rows, &TileRows::rowsInserted);
    QSignalSpy reset(&rows, &TileRows::modelReset);

    source->appendRow({itemNamed(QStringLiteral("b0"), QStringLiteral("2024"))});
    source->appendRow({itemNamed(QStringLiteral("b1"), QStringLiteral("2023"))});

    QCOMPARE(shown(rows),
             QStringList({QStringLiteral("# 2024"),
                          QStringLiteral("a0 a1 a2"),
                          QStringLiteral("a3 b0 -"),
                          QStringLiteral("# 2023"),
                          QStringLiteral("b1 - -")}));
    QCOMPARE(reset.size(), 0);
    QCOMPARE(removed.size(), 1);
    QCOMPARE(removed.at(0).at(1).toInt(), 2);    // the row of a3, to come again with b0
    QCOMPARE(inserted.last().at(1).toInt(), 3);  // b1 kept the row of a3 and b0
    QCOMPARE(inserted.last().at(2).toInt(), 4);
    QCOMPARE(rows.cellOf(5), QPoint(0, 4));
}

// The rows after it show other items under the same numbers: they come again too.
void TestTileRows::showsAnItemRemovedInTheMiddle()
{
    const auto source = itemsIn({{}, {}, {}, {}, {}, {}, {}, {}, {}}, false);
    TileRows rows;
    const QAbstractItemModelTester tester(&rows, QAbstractItemModelTester::FailureReportingMode::QtTest);
    rows.setColumns(3);
    rows.setSourceModel(source.get());
    QSignalSpy removed(&rows, &TileRows::rowsRemoved);

    source->removeRow(1);

    QCOMPARE(shown(rows),
             QStringList({QStringLiteral("a0 a2 a3"), QStringLiteral("a4 a5 a6"), QStringLiteral("a7 a8 -")}));
    QCOMPARE(removed.size(), 1);
    QCOMPARE(removed.at(0).at(1).toInt(), 0);
    QCOMPARE(rows.cellOf(7), QPoint(1, 2));
    QCOMPARE(rows.cellOf(8), QPoint(-1, -1));
}

void TestTileRows::forwardsDataChangesToTheTilesCells()
{
    const auto source =
        itemsIn({QStringLiteral("2024"), QStringLiteral("2024"), QStringLiteral("2024"), QStringLiteral("2024")});
    TileRows rows;
    const QAbstractItemModelTester tester(&rows, QAbstractItemModelTester::FailureReportingMode::QtTest);
    rows.setColumns(3);
    rows.setSourceModel(source.get());
    QSignalSpy changed(&rows, &TileRows::dataChanged);
    QSignalSpy removed(&rows, &TileRows::rowsRemoved);

    source->item(3)->setData(QStringLiteral("renamed"), nameRole);

    QCOMPARE(changed.size(), 1);
    QCOMPARE(changed.at(0).at(0).toModelIndex(), rows.index(2, 0));
    QCOMPARE(changed.at(0).at(1).toModelIndex(), rows.index(2, 2));
    QCOMPARE(changed.at(0).at(2).value<QList<int>>(), QList<int>({nameRole}));
    QCOMPARE(rows.index(2, 0).data(nameRole).toString(), QStringLiteral("renamed"));
    QCOMPARE(removed.size(), 0);
}

void TestTileRows::laysOutAgainWhenAnItemsGroupChanges()
{
    const auto source =
        itemsIn({QStringLiteral("2024"), QStringLiteral("2024"), QStringLiteral("2024"), QStringLiteral("2024")});
    TileRows rows;
    const QAbstractItemModelTester tester(&rows, QAbstractItemModelTester::FailureReportingMode::QtTest);
    rows.setColumns(3);
    rows.setSourceModel(source.get());

    source->item(3)->setData(QStringLiteral("2023"), groupRole);

    QCOMPARE(shown(rows),
             QStringList({QStringLiteral("# 2024"),
                          QStringLiteral("a0 a1 a2"),
                          QStringLiteral("# 2023"),
                          QStringLiteral("a3 - -")}));
    QCOMPARE(rows.cellOf(3), QPoint(0, 3));
    QCOMPARE(rows.nextHeading(0), 2);  // the headings follow the rows
}

void TestTileRows::followsAResetOfTheSource()
{
    const auto source = itemsIn({QStringLiteral("2024"), QStringLiteral("2024")});
    TileRows rows;
    const QAbstractItemModelTester tester(&rows, QAbstractItemModelTester::FailureReportingMode::QtTest);
    rows.setSourceModel(source.get());
    QSignalSpy reset(&rows, &TileRows::modelReset);

    source->clear();
    source->appendRow({itemNamed(QStringLiteral("c0"), QStringLiteral("2022"))});

    QCOMPARE(reset.size(), 1);
    QCOMPARE(shown(rows), QStringList({QStringLiteral("# 2022"), QStringLiteral("c0")}));
}

void TestTileRows::emptiesWhenTheSourceGoes()
{
    auto source = itemsIn({QStringLiteral("2024"), QStringLiteral("2024")});
    TileRows rows;
    const QAbstractItemModelTester tester(&rows, QAbstractItemModelTester::FailureReportingMode::QtTest);
    rows.setSourceModel(source.get());

    source.reset();

    QCOMPARE(rows.rowCount(), 0);
    QCOMPARE(rows.sourceModel(), nullptr);
    QCOMPARE(rows.cellOf(0), QPoint(-1, -1));
}

void TestTileRows::removesTheRowOfTheLastItem()
{
    const auto source = itemsIn({{}, {}, {}, {}}, false);
    TileRows rows;
    const QAbstractItemModelTester tester(&rows, QAbstractItemModelTester::FailureReportingMode::QtTest);
    rows.setColumns(3);
    rows.setSourceModel(source.get());

    source->removeRow(3);

    QCOMPARE(shown(rows), QStringList({QStringLiteral("a0 a1 a2")}));
    QCOMPARE(rows.cellOf(3), QPoint(-1, -1));
    QCOMPARE(rows.cellOf(2), QPoint(2, 0));
}

// A change that names no roles may be one of the group.
void TestTileRows::laysOutAgainForAChangeOfAnyRole()
{
    const auto source = itemsIn({QStringLiteral("2024"), QStringLiteral("2024")});
    TileRows rows;
    const QAbstractItemModelTester tester(&rows, QAbstractItemModelTester::FailureReportingMode::QtTest);
    rows.setSourceModel(source.get());
    {
        const QSignalBlocker quiet(source.get());
        source->item(1)->setData(QStringLiteral("2023"), groupRole);
    }

    Q_EMIT source->dataChanged(source->index(1, 0), source->index(1, 0));

    QCOMPARE(
        shown(rows),
        QStringList({QStringLiteral("# 2024"), QStringLiteral("a0"), QStringLiteral("# 2023"), QStringLiteral("a1")}));
}

void TestTileRows::followsOnlyItsSource()
{
    const auto first = itemsIn({QStringLiteral("2024")});
    const auto second = itemsIn({{}, {}}, false);
    TileRows rows;
    const QAbstractItemModelTester tester(&rows, QAbstractItemModelTester::FailureReportingMode::QtTest);
    rows.setSourceModel(first.get());
    QSignalSpy sourceChanged(&rows, &TileRows::sourceModelChanged);

    rows.setSourceModel(second.get());
    rows.setSourceModel(second.get());
    QSignalSpy reset(&rows, &TileRows::modelReset);
    first->appendRow({itemNamed(QStringLiteral("b0"), QStringLiteral("2023"))});
    first->clear();

    QCOMPARE(sourceChanged.size(), 1);
    QCOMPARE(reset.size(), 0);
    QCOMPARE(shown(rows), QStringList({QStringLiteral("a0"), QStringLiteral("a1")}));
    QCOMPARE(rows.roleNames().value(groupRole), QByteArray());
}

void TestTileRows::followsASortOfTheSource()
{
    const auto source = itemsIn({QStringLiteral("2023"), QStringLiteral("2024")});
    TileRows rows;
    const QAbstractItemModelTester tester(&rows, QAbstractItemModelTester::FailureReportingMode::QtTest);
    rows.setSourceModel(source.get());

    source->setSortRole(groupRole);
    source->sort(0, Qt::DescendingOrder);

    QCOMPARE(
        shown(rows),
        QStringList({QStringLiteral("# 2024"), QStringLiteral("a1"), QStringLiteral("# 2023"), QStringLiteral("a0")}));
}

void TestTileRows::followsAMoveInTheSource()
{
    QStringListModel source({QStringLiteral("x"), QStringLiteral("y"), QStringLiteral("z")});
    TileRows rows;
    const QAbstractItemModelTester tester(&rows, QAbstractItemModelTester::FailureReportingMode::QtTest);
    rows.setColumns(3);
    rows.setSourceModel(&source);
    QSignalSpy reset(&rows, &TileRows::modelReset);

    QVERIFY(source.moveRows({}, 2, 1, {}, 0));

    QCOMPARE(reset.size(), 1);
    QCOMPARE(rows.index(0, 0).data(Qt::DisplayRole).toString(), QStringLiteral("z"));
    QCOMPARE(rows.cellOf(2), QPoint(2, 0));
    QCOMPARE(rows.index(0, 2).data(Qt::DisplayRole).toString(), QStringLiteral("y"));
}

// As QML's ListModel, which has its roles from its first item on
void TestTileRows::findsTheGroupsOfASourceThatHadNoRoles()
{
    QStandardItemModel source;
    TileRows rows;
    const QAbstractItemModelTester tester(&rows, QAbstractItemModelTester::FailureReportingMode::QtTest);
    rows.setSourceModel(&source);

    source.setItemRoleNames({{nameRole, "name"}, {groupRole, "group"}});
    source.appendRow({itemNamed(QStringLiteral("a0"), QStringLiteral("2024"))});

    QCOMPARE(shown(rows), QStringList({QStringLiteral("# 2024"), QStringLiteral("a0")}));
}

}  // namespace photobook::library

QTEST_GUILESS_MAIN(photobook::library::TestTileRows)

#include "TestTileRows.moc"
