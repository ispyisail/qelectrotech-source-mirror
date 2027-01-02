/*
	Copyright 2006-2026 The QElectroTech Team
	This file is part of QElectroTech.

	QElectroTech is free software: you can redistribute it and/or modify
	it under the terms of the GNU General Public License as published by
	the Free Software Foundation, either version 2 of the License, or
	(at your option) any later version.

	QElectroTech is distributed in the hope that it will be useful,
	but WITHOUT ANY WARRANTY; without even the implied warranty of
	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
	GNU General Public License for more details.

	You should have received a copy of the GNU General Public License
	along with QElectroTech.  If not, see <http://www.gnu.org/licenses/>.
*/
#include "ElementsCollection/elementslocation.h"
#include "ElementsCollection/xmlelementcollection.h"
#include "diagram.h"
#include "factory/elementfactory.h"
#include "plc/plcaddresses.h"
#include "qetapptest.h"
#include "qetgraphicsitem/element.h"
#include "qetproject.h"
#include "ui/masterpropertieswidget.h"
#include "undocommand/linkelementcommand.h"
#include "utils/qetsettings.h"

#include <QComboBox>
#include <QDomDocument>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QScopeGuard>
#include <QTimer>
#include <QUndoStack>
#include <QUuid>
#include <QtTest>

/**
	The addresses of a PLC card counted on from its first one
	(PlcAddresses), and the window asking it.
*/
class tst_plcaddresses : public QObject
{
	Q_OBJECT

	Element *symbol(Diagram *diagram, bool master, QPointF at)
	{
		const QString kind = master ? QStringLiteral("plc_card") : QStringLiteral("plc_point");
		auto *collection = diagram->project()->embeddedElementCollection();
		if (!collection->exist(QStringLiteral("import/") + kind + QStringLiteral(".elmt"))) {
			QDomDocument definition;
			definition.setContent(QString(
				R"(<definition type="element" link_type="%1" uuid="%2" width="40" height="60" hotspot_x="20" hotspot_y="30">
<names><name lang="en">%3</name></names>
<kindInformations><kindInformation name="type">plc</kindInformation></kindInformations>
<description><line x1="-20" y1="-30" x2="20" y2="-30"/>
<terminal x="0" y="30" orientation="s" uuid="%4"/></description></definition>)")
				.arg(master ? QStringLiteral("master") : QStringLiteral("slave"),
					 QUuid::createUuid().toString(), kind, QUuid::createUuid().toString()));
			if (!collection->addElementDefinition(QStringLiteral("import"), kind,
												  definition.documentElement()))
				return nullptr;
		}
		int state = 0;
		Element *element = ElementFactory::Instance()->createElement(
			ElementsLocation(QStringLiteral("embed://import/") + kind + QStringLiteral(".elmt"),
							 diagram->project()), nullptr, &state);
		if (state || !element) return nullptr;
		diagram->addItem(element);
		element->setPos(at);
		return element;
	}

		/// A card of @p inputs inputs, then @p outputs outputs
	Element *card(Diagram *folio, int inputs, int outputs)
	{
		Element *card = symbol(folio, true, {100, 100});
		if (!card) return nullptr;
		ElementData data = card->elementData();
		auto plc = data.plcMasterData();
		plc.ios.clear();
		for (int i = 0 ; i < inputs + outputs ; ++i) {
			ElementData::PlcIO io;
			io.type = i < inputs ? ElementData::EntreeDigitale
								 : ElementData::SortieDigitale;
			io.address = QStringLiteral("P%1").arg(i);
			io.functionText = QStringLiteral("Text %1").arg(i);
			io.terminals = QStringList{io.address};
			plc.ios << io;
		}
		data.setPlcMasterData(plc);
		card->setElementData(data);
		return card;
	}

	static QStringList addressesOf(const Element *card)
	{
		QStringList addresses;
		const ElementData data = card->elementData();
		for (const auto &io : data.plcMasterData().ios)
			addresses << io.address;
		return addresses;
	}

private slots:
	void countsOn_data()
	{
		QTest::addColumn<QString>("first");
		QTest::addColumn<int>("count");
		QTest::addColumn<int>("base");
		QTest::addColumn<int>("word");
		QTest::addColumn<int>("at");
		QTest::addColumn<QString>("address");

		QTest::newRow("decimal") << "I:2/0" << 32 << 10 << 0 << 31 << "I:2/31";
		QTest::newRow("another sign") << "Local:1:I.Data.0" << 16 << 10 << 0 << 15 << "Local:1:I.Data.15";
		QTest::newRow("from the middle") << "O:4/8" << 8 << 10 << 0 << 7 << "O:4/15";
		QTest::newRow("zeros in front") << "1:I.Ch00" << 12 << 10 << 0 << 11 << "1:I.Ch11";
		QTest::newRow("octal") << "I:001/00" << 16 << 8 << 0 << 8 << "I:001/10";
		QTest::newRow("hexadecimal") << "X0" << 16 << 16 << 0 << 15 << "XF";
		QTest::newRow("hexadecimal, small") << "x0a" << 2 << 16 << 0 << 1 << "x0b";
		QTest::newRow("next byte") << "I0.0" << 16 << 10 << 8 << 8 << "I1.0";
		QTest::newRow("next byte, decimal") << "%QX9.7" << 2 << 10 << 8 << 1 << "%QX10.0";
		QTest::newRow("next octal word") << "I:007/17" << 2 << 8 << 16 << 1 << "I:010/00";
		QTest::newRow("number alone") << "100" << 3 << 10 << 0 << 2 << "102";
	}

	void countsOn()
	{
		QFETCH(QString, first);
		QFETCH(int, count);
		QFETCH(int, base);
		QFETCH(int, word);
		QFETCH(int, at);
		QFETCH(QString, address);
		const QStringList got = PlcAddresses::series(first, count, {base, word});
		QCOMPARE(got.size(), count);
		QCOMPARE(got.first(), first);
		QCOMPARE(got.at(at), address);
	}

	void refusesWhatCannotCount()
	{
		const QList<std::pair<QString, PlcAddresses::Counting>> bad{
			{QStringLiteral("INPUT"), {10, 0}},
			{QStringLiteral("I:2/8"), {8, 0}},
			{QStringLiteral("I:2/81"), {8, 0}},
			{QStringLiteral("I:2/16"), {10, 16}},
			{QStringLiteral("I5"), {10, 8}},
			{QStringLiteral("99999999999999999999999"), {10, 0}}};
		for (const auto &[text, counting] : bad) {
			QString error;
			QVERIFY2(PlcAddresses::series(text, 4, counting, &error).isEmpty(),
					 qPrintable(text));
			QVERIFY(!error.isEmpty());
		}
	}

		/// Each type from its own first address, in one step; the texts
		/// and terminals stay, and a linked point shows its new address
	void cardGetsItsAddresses()
	{
		QETProject project;
		Diagram *folio = project.addNewDiagram();
		Element *plc = card(folio, 4, 2);
		Element *point = symbol(folio, false, {400, 300});
		QVERIFY(plc && point);
		auto *link = new LinkElementCommand(point);
		link->setLink(plc);
		link->setGroupIndex(5);
		project.undoStack()->push(link);
		const auto shown = [point]() {
			return point->elementInformations().value(QStringLiteral("plc_address")).toString();
		};
		QCOMPARE(shown(), QStringLiteral("P5"));
		const QStringList before = addressesOf(plc);

		const int steps = project.undoStack()->count();
		QUndoCommand *undo = PlcAddresses::apply(plc, {
			{ElementData::EntreeDigitale, QStringLiteral("I:2/0")},
			{ElementData::SortieDigitale, QStringLiteral("O:3/6")}}, {});
		QVERIFY(undo);
		project.undoStack()->push(undo);
		QCOMPARE(project.undoStack()->count(), steps + 1);
		QCOMPARE(addressesOf(plc), QStringList({
			QStringLiteral("I:2/0"), QStringLiteral("I:2/1"),
			QStringLiteral("I:2/2"), QStringLiteral("I:2/3"),
			QStringLiteral("O:3/6"), QStringLiteral("O:3/7")}));
		const ElementData data = plc->elementData();
		QCOMPARE(data.plcMasterData().ios.at(5).functionText, QStringLiteral("Text 5"));
		QCOMPARE(data.plcMasterData().ios.at(5).terminals, QStringList{QStringLiteral("P5")});
		QCOMPARE(shown(), QStringLiteral("O:3/7"));

		project.undoStack()->undo();
		QCOMPARE(addressesOf(plc), before);
		QCOMPARE(shown(), QStringLiteral("P5"));
	}

		/// A type without a first address is left alone, and nothing at all
		/// is no step
	void emptyLeavesThemAlone()
	{
		QETProject project;
		Element *plc = card(project.addNewDiagram(), 2, 1);
		QVERIFY(plc);
		std::unique_ptr<QUndoCommand> none(PlcAddresses::apply(
			plc, {{ElementData::EntreeDigitale, QString()}}, {}));
		QVERIFY(!none);
		std::unique_ptr<QUndoCommand> undo(PlcAddresses::apply(
			plc, {{ElementData::SortieDigitale, QStringLiteral("Q0")}}, {}));
		QVERIFY(undo);
		undo->redo();
		QCOMPARE(addressesOf(plc), QStringList({
			QStringLiteral("P0"), QStringLiteral("P1"), QStringLiteral("Q0")}));
	}

		/// The window shows what the last address becomes, and stays open
		/// while the first one cannot be counted on from
	void windowAsks()
	{
		QETProject project;
		Element *plc = card(project.addNewDiagram(), 16, 0);
		QVERIFY(plc);
		PlcAddressesDialog dialog(plc);
		auto *first = dialog.findChild<QLineEdit *>(QStringLiteral("plcFirst_")
				+ ElementData::plcIOTypeToString(ElementData::EntreeDigitale));
		auto *last = dialog.findChild<QLabel *>(QStringLiteral("plcLast"));
		auto *base = dialog.findChild<QComboBox *>(QStringLiteral("plcBase"));
		QVERIFY(first && last && base);
		QCOMPARE(dialog.findChildren<QLineEdit *>().size(), 1);
		base->setCurrentIndex(base->findData(8));
		first->setText(QStringLiteral("I:2/0"));
		QVERIFY(last->text().contains(QStringLiteral("I:2/17")));
		first->setText(QStringLiteral("I:2/9"));
		dialog.show();
		dialog.accept();
		QVERIFY(dialog.isVisible());
		base->setCurrentIndex(base->findData(10));
		dialog.accept();
		QVERIFY(!dialog.isVisible());
		QCOMPARE(dialog.result(), int(QDialog::Accepted));
	}

		/// The list of the card has the button only with the setting, and
		/// it asks and fills in
	void buttonOfTheList()
	{
		const bool was = QetSettings::askPlcAddresses();
		const auto back = qScopeGuard([was]() {QetSettings::setAskPlcAddresses(was);});
		QETProject project;
		Element *plc = card(project.addNewDiagram(), 3, 0);
		QVERIFY(plc);
		QetSettings::setAskPlcAddresses(false);
		{
			MasterPropertiesWidget widget(plc);
			auto *button = widget.findChild<QPushButton *>(QStringLiteral("plcAddresses"));
			QVERIFY(button && button->isHidden());
		}
		QetSettings::setAskPlcAddresses(true);
		MasterPropertiesWidget widget(plc);
		auto *button = widget.findChild<QPushButton *>(QStringLiteral("plcAddresses"));
		QVERIFY(button && !button->isHidden());
		bool asked = false;
		QTimer::singleShot(0, this, [&asked]() {
			auto *dialog = qobject_cast<PlcAddressesDialog *>(QApplication::activeModalWidget());
			if (!dialog) return;
			asked = true;
			dialog->findChild<QLineEdit *>()->setText(QStringLiteral("I:1/0"));
			dialog->accept();
		});
		button->click();
		QVERIFY(asked);
		QCOMPARE(addressesOf(plc).last(), QStringLiteral("I:1/2"));
	}

	void writtenTheUsualWay_data()
	{
		QTest::addColumn<QString>("first");
		QTest::addColumn<int>("base");
		QTest::addColumn<int>("word");
		QTest::addColumn<int>("count");
		QTest::addColumn<QString>("last");
			//No zero put before a number which had none
		QTest::newRow("next word") << "I0.10" << 10 << 16 << 7 << "I1.0";
		QTest::newRow("a zero before it stays") << "I0.06" << 10 << 16 << 11 << "I1.00";
			//The letters of the name are no digits
		QTest::newRow("B0") << "B0" << 16 << 0 << 17 << "B10";
		QTest::newRow("B0F") << "B0F" << 16 << 0 << 2 << "B10";
		QTest::newRow("point F") << "I0.E" << 16 << 16 << 3 << "I1.0";
		QTest::newRow("XA0") << "XA0" << 16 << 0 << 17 << "XB0";
			//Words are counted 9, 10 with points 0 to F
		QTest::newRow("MD9.F") << "MD9.F" << 16 << 16 << 2 << "MD10.0";
		QTest::newRow("D9.F") << "D9.F" << 16 << 16 << 2 << "D10.0";
		QTest::newRow("9.F") << "9.F" << 16 << 16 << 2 << "10.0";
		QTest::newRow("W1F.F") << "W1F.F" << 16 << 16 << 2 << "W20.0";
		QTest::newRow("DB1.F") << "DB1.F" << 16 << 16 << 2 << "DB2.0";
	}
	void writtenTheUsualWay()
	{
		QFETCH(QString, first);
		QFETCH(int, base);
		QFETCH(int, word);
		QFETCH(int, count);
		QFETCH(QString, last);
		const QStringList got = PlcAddresses::series(first, count, {base, word});
		QCOMPARE(got.size(), count);
		QCOMPARE(got.first(), first);
		QCOMPARE(got.last(), last);
	}

		/// The table of the card is edited without undo steps: undo of the
		/// addresses takes nothing typed there away
	void undoLeavesTheOtherColumns()
	{
		QETProject project;
		Element *plc = card(project.addNewDiagram(), 2, 0);
		const auto entry = [plc]() {
			return ElementData(plc->elementData()).plcMasterData().ios.at(0);
		};
		const QString address = entry().address;
		project.undoStack()->push(PlcAddresses::apply(plc, {{ElementData::EntreeDigitale, QStringLiteral("I0")}}, {}));
		QCOMPARE(entry().address, QStringLiteral("I0"));
		ElementData data = plc->elementData();
		ElementData::PlcMasterData table = data.plcMasterData();
		table.ios[0].functionText = QStringLiteral("Motor runs");
		data.setPlcMasterData(table);
		plc->setElementData(data);
		project.undoStack()->undo();
		QCOMPARE(entry().address, address);
		QCOMPARE(entry().functionText, QStringLiteral("Motor runs"));
		project.undoStack()->redo();
		QCOMPARE(entry().address, QStringLiteral("I0"));
		QCOMPARE(entry().functionText, QStringLiteral("Motor runs"));
	}
};

QET_APP_TEST_MAIN(tst_plcaddresses)
#include "tst_plcaddresses.moc"
