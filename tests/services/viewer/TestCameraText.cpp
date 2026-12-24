/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include <QTest>

#include "hlp/CameraText.hpp"

namespace photobook::viewer
{

class TestCameraText : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void namesTheMakerOnce_data();
    void namesTheMakerOnce();
    void tellsFirmwareFromPrograms_data();
    void tellsFirmwareFromPrograms();
};

void TestCameraText::namesTheMakerOnce_data()
{
    QTest::addColumn<QString>("make");
    QTest::addColumn<QString>("model");
    QTest::addColumn<QString>("text");

    QTest::newRow("apart") << "FUJIFILM" << "FinePix XP30" << "FUJIFILM FinePix XP30";
    QTest::newRow("in the model") << "Canon" << "Canon EOS 6D" << "Canon EOS 6D";
    QTest::newRow("in other letters") << "Huawei" << "HUAWEI CUN-L21" << "HUAWEI CUN-L21";
    QTest::newRow("its first word") << "LG Electronics" << "LG-K420" << "LG-K420";
    QTest::newRow("small letters") << "samsung" << "Galaxy S23" << "Samsung Galaxy S23";
    QTest::newRow("mixed letters") << "myPhone" << "Hammer Energy" << "myPhone Hammer Energy";
    QTest::newRow("no maker") << "" << "Nokia 5.1" << "Nokia 5.1";
    QTest::newRow("no model") << "Canon" << "" << "Canon";
    QTest::newRow("neither") << "" << "" << "";
}

void TestCameraText::namesTheMakerOnce()
{
    QFETCH(const QString, make);
    QFETCH(const QString, model);

    QTEST(cameraText(make, model), "text");
}

void TestCameraText::tellsFirmwareFromPrograms_data()
{
    QTest::addColumn<bool>("firmware");

    for (const char* software : {"S928BXXU3AXH7",
                                 "EVA-L09C432B504",
                                 "17.5.1",
                                 "vince-user 8.1.0 OPM1.171019.019 V10.2.3.0.OEGMIXM release-keys"})
    {
        QTest::newRow(software) << true;
    }

    for (const char* software : {"Adobe Photoshop Lightroom 6.7 (Windows)",
                                 "MediaTek Camera Application",
                                 "Digital Camera FinePix XP30 Ver1.03",
                                 "HDR+ 1.0.76504408",
                                 "darktable-4.6.0",
                                 "RAWTOOL-4.2beta",
                                 "GIMP 2.10.2",
                                 "GIMP",
                                 "Google",
                                 ""})
    {
        QTest::newRow(software) << false;
    }
}

void TestCameraText::tellsFirmwareFromPrograms()
{
    QTEST(isFirmware(QString::fromUtf8(QTest::currentDataTag())), "firmware");
}

}  // namespace photobook::viewer

QTEST_GUILESS_MAIN(photobook::viewer::TestCameraText)

#include "TestCameraText.moc"
