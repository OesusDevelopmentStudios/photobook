/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include <memory>

#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include "Settings.hpp"
#include "SidebarWidth.hpp"

namespace photobook::settings
{

class TestSidebarWidth : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void init();

    void hasAWidthAtFirst();
    void remembersEachSidebarsWidth();
    void isNeverNarrowerThanItsMinimum();
    void resetsToTheFirstWidth();

private:
    using Sidebar = SidebarWidth::Sidebar;

    std::unique_ptr<QTemporaryDir> m_folder;
    std::unique_ptr<Settings> m_settings;
};

void TestSidebarWidth::init()
{
    m_folder = std::make_unique<QTemporaryDir>();
    m_settings = std::make_unique<Settings>(m_folder->filePath(QStringLiteral("photobookrc")));
}

void TestSidebarWidth::hasAWidthAtFirst()
{
    QCOMPARE(SidebarWidth(m_settings.get(), Sidebar::Library).width(), 14);
    QCOMPARE(SidebarWidth(m_settings.get(), Sidebar::TagPane).width(), 14);
    QCOMPARE(SidebarWidth(m_settings.get(), Sidebar::SettingsPage).width(), 13);
}

void TestSidebarWidth::remembersEachSidebarsWidth()
{
    SidebarWidth library(m_settings.get(), Sidebar::Library);
    QSignalSpy changed(&library, &SidebarWidth::widthChanged);

    library.setWidth(17.5);
    library.setWidth(17.5);
    SidebarWidth(m_settings.get(), Sidebar::TagPane).setWidth(20);
    SidebarWidth(m_settings.get(), Sidebar::SettingsPage).setWidth(15);

    QCOMPARE(changed.size(), 1);
    // New ones read the settings, as those made when the application starts.
    QCOMPARE(SidebarWidth(m_settings.get(), Sidebar::Library).width(), 17.5);
    QCOMPARE(SidebarWidth(m_settings.get(), Sidebar::TagPane).width(), 20);
    QCOMPARE(SidebarWidth(m_settings.get(), Sidebar::SettingsPage).width(), 15);
}

void TestSidebarWidth::isNeverNarrowerThanItsMinimum()
{
    SidebarWidth library(m_settings.get(), Sidebar::Library);
    library.setWidth(2);
    QCOMPARE(library.minimum(), 10);
    QCOMPARE(library.width(), 10);

    m_settings->setSidebarWidth(Sidebar::SettingsPage, 3);  // e.g. changed by hand in the file
    const SidebarWidth settingsPage(m_settings.get(), Sidebar::SettingsPage);
    QCOMPARE(settingsPage.minimum(), 13);
    QCOMPARE(settingsPage.width(), 13);
}

void TestSidebarWidth::resetsToTheFirstWidth()
{
    SidebarWidth tagPane(m_settings.get(), Sidebar::TagPane);
    tagPane.setWidth(20);

    tagPane.reset();

    QCOMPARE(tagPane.width(), 14);
    QCOMPARE(SidebarWidth(m_settings.get(), Sidebar::TagPane).width(), 14);
}

}  // namespace photobook::settings

QTEST_GUILESS_MAIN(photobook::settings::TestSidebarWidth)

#include "TestSidebarWidth.moc"
