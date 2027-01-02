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
#include "diagramevent/diagrameventaddelement.h"
#include "factory/elementfactory.h"
#include "plc/plcchannelplacement.h"
#include "properties/elementdata.h"
#include "qetapp.h"
#include "qetgraphicsitem/dynamicelementtextitem.h"
#include "qetapptest.h"
#include "qetgraphicsitem/element.h"
#include "qetproject.h"
#include "ui/plcchanneldialog.h"
#include "undocommand/linkelementcommand.h"

#include <QApplication>
#include <QDomDocument>
#include <QGraphicsSceneMouseEvent>
#include <QKeyEvent>
#include <QLabel>
#include <QPushButton>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QTreeWidget>
#include <QUndoStack>
#include <QUuid>
#include <QtTest>

/**
	IEC 61082-1, 7.4.7: Project > Place a PLC channel... places the
	channel symbol of a free entry of a PLC card where the user clicks,
	linked to the entry in the same undo step, and then the next free
	entry of the card.
*/
class tst_plcchannelplacement : public QObject
{
	Q_OBJECT

		/// A PLC card (master), a PLC point (slave) or a coil (master)
	static bool define(QETProject &project, const QString &name,
					   const QString &link_type, const QString &type)
	{
		auto *collection = project.embeddedElementCollection();
		if (collection->exist(QStringLiteral("import/%1.elmt").arg(name))) return true;
		QDomDocument definition;
		definition.setContent(QString(
			R"(<definition type="element" link_type="%1" uuid="%2" width="40" height="60" hotspot_x="20" hotspot_y="30">
<names><name lang="en">%3</name></names>
<kindInformations><kindInformation name="type">%4</kindInformation></kindInformations>
<description><rect x="-10" y="-10" width="20" height="20"/>
<terminal x="0" y="-30" orientation="n" uuid="%5"/></description></definition>)")
			.arg(link_type, QUuid::createUuid().toString(), name, type,
				 QUuid::createUuid().toString()));
		return collection->addElementDefinition(QStringLiteral("import"), name,
												definition.documentElement());
	}

	static ElementsLocation location(QETProject &project, const QString &name)
	{
		return ElementsLocation(QStringLiteral("embed://import/%1.elmt").arg(name), &project);
	}

	static Element *place(Diagram *diagram, const QString &name, QPointF at)
	{
		int state = 0;
		Element *element = ElementFactory::Instance()->createElement(
			location(*diagram->project(), name), nullptr, &state);
		if (state || !element) return nullptr;
		diagram->addItem(element);
		element->setPos(at);
		return element;
	}

		/// A card -A1 of three digital inputs on @p diagram
	Element *card(QETProject &project, Diagram *diagram)
	{
		if (!define(project, QStringLiteral("card"), QStringLiteral("master"), QStringLiteral("plc"))
			|| !define(project, QStringLiteral("point"), QStringLiteral("slave"), QStringLiteral("plc")))
			return nullptr;
		Element *card = place(diagram, QStringLiteral("card"), {100, 100});
		if (!card) return nullptr;
		ElementData data = card->elementData();
		auto plc = data.plcMasterData();
		for (int i = 0 ; i < 3 ; ++i) {
			ElementData::PlcIO io;
			io.type = ElementData::EntreeDigitale;
			io.address = QStringLiteral("I0.%1").arg(i);
			io.functionText = QStringLiteral("F%1").arg(i + 1);
			plc.ios << io;
		}
		data.setPlcMasterData(plc);
		card->setElementData(data);
		DiagramContext info = card->elementInformations();
		info.addValue(QStringLiteral("label"), QStringLiteral("-A1"));
		card->setElementInformations(info);
		return card;
	}

	static void click(Diagram *diagram, QPointF at)
	{
		auto *placing = qobject_cast<DiagramEventAddElement *>(diagram->eventInterface());
		QVERIFY(placing);
		QGraphicsSceneMouseEvent release(QEvent::GraphicsSceneMouseRelease);
		release.setButton(Qt::LeftButton);
		release.setScenePos(at);
		placing->mouseReleaseEvent(&release);
	}

	static void rightClick(Diagram *diagram)
	{
		auto *placing = qobject_cast<DiagramEventAddElement *>(diagram->eventInterface());
		QVERIFY(placing);
		QGraphicsSceneMouseEvent release(QEvent::GraphicsSceneMouseRelease);
		release.setButton(Qt::RightButton);
		placing->mouseReleaseEvent(&release);
	}

		/// The next entry follows after the double click time
	static void waitForNext()
	{
		QTest::qWait(QApplication::doubleClickInterval() + 100);
	}

	static Element *slaveAt(Element *card, int index)
	{
		return card->linkedSlaveForIo(index);
	}

private slots:
	void initTestCase() { QETApp::instance(); }

	void freeEntriesAndSymbols()
	{
		QETProject project;
		Diagram *diagram = project.addNewDiagram();
		Element *a1 = card(project, diagram);
		QVERIFY(a1);
		QVERIFY(define(project, QStringLiteral("coil"), QStringLiteral("master"), QStringLiteral("coil")));
		QCOMPARE(PlcChannelPlacement::freeEntries(a1), QList<int>({0, 1, 2}));
		const auto cards = PlcChannelPlacement::cardsWithFreeEntries(&project);
		QCOMPARE(cards.size(), 1);
		QCOMPARE(cards.first().first, a1);
		QCOMPARE(cards.first().second, QList<int>({0, 1, 2}));
		QVERIFY(PlcChannelPlacement::isChannelSymbol(location(project, QStringLiteral("point"))));
		QVERIFY(!PlcChannelPlacement::isChannelSymbol(location(project, QStringLiteral("coil"))));
		QVERIFY(!PlcChannelPlacement::isChannelSymbol(location(project, QStringLiteral("card"))));
	}

		/// Dropped where clicked, linked to the entry, in one undo step
	void placedAndLinked()
	{
		QETProject project;
		Diagram *diagram = project.addNewDiagram();
		Diagram *second = project.addNewDiagram();
		Element *a1 = card(project, diagram);
		QVERIFY(a1);
		QETApp::registerProject(&project);
		const auto registered = qScopeGuard([&project]() {QETApp::unregisterProject(&project);});
		DiagramEventAddElement *placing = PlcChannelPlacement::begin(
			a1, 1, location(project, QStringLiteral("point")), second, {300, 300});
		QVERIFY(placing);
		second->setEventInterface(placing);
		click(second, {300, 300});
		Element *channel = slaveAt(a1, 1);
		QVERIFY(channel);
		QCOMPARE(channel->diagram(), second);
		QCOMPARE(channel->elementInformations().value(QStringLiteral("plc_address")).toString(),
				 QStringLiteral("I0.1"));
		QCOMPARE(PlcChannelPlacement::freeEntries(a1), QList<int>({0, 2}));
			// Taken: it cannot be placed again
		QVERIFY(!PlcChannelPlacement::begin(a1, 1, location(project, QStringLiteral("point")),
											second, {300, 300}));

		second->undoStack().undo();
		QVERIFY(!slaveAt(a1, 1));
		QVERIFY(!second->elements().contains(channel));
		second->undoStack().redo();
		QCOMPARE(slaveAt(a1, 1), channel);
	}

		/// Texts of the symbol show the address and the function of its
		/// entry, and follow when the card changes them
	void theSymbolShowsAddressAndFunction()
	{
		QETProject project;
		Diagram *diagram = project.addNewDiagram();
		Element *a1 = card(project, diagram);
		QVERIFY(a1);
		QETApp::registerProject(&project);
		const auto registered = qScopeGuard([&project]() {QETApp::unregisterProject(&project);});
		diagram->setEventInterface(PlcChannelPlacement::begin(
			a1, 1, location(project, QStringLiteral("point")), diagram, {300, 300}));
		click(diagram, {300, 300});
		Element *channel = slaveAt(a1, 1);
		QVERIFY(channel);
		const auto text = [channel](const QString &key) {
			auto *item = new DynamicElementTextItem(channel);
			item->setTextFrom(DynamicElementTextItem::ElementInfo);
			item->setInfoName(key);
			channel->addDynamicTextItem(item);
			return item;
		};
		DynamicElementTextItem *address = text(QStringLiteral("plc_address"));
		DynamicElementTextItem *function = text(QStringLiteral("plc_function"));
		QCOMPARE(address->toPlainText(), QStringLiteral("I0.1"));
		QCOMPARE(function->toPlainText(), QStringLiteral("F2"));

		ElementData data = a1->elementData();
		auto plc = data.plcMasterData();
		plc.ios[1].address = QStringLiteral("I4.6");
		plc.ios[1].functionText = QStringLiteral("Motor 7 in auto");
		data.setPlcMasterData(plc);
		a1->setElementData(data);
		QTRY_COMPARE(address->toPlainText(), QStringLiteral("I4.6"));
		QTRY_COMPARE(function->toPlainText(), QStringLiteral("Motor 7 in auto"));
	}

		/// One after the other: the next free entry follows, until the
		/// user gives up
	void oneAfterTheOther()
	{
		QETProject project;
		Diagram *diagram = project.addNewDiagram();
		Element *a1 = card(project, diagram);
		QVERIFY(a1);
		QETApp::registerProject(&project);
		const auto registered = qScopeGuard([&project]() {QETApp::unregisterProject(&project);});
		QHash<int, ElementsLocation> symbols{
			{int(ElementData::EntreeDigitale), location(project, QStringLiteral("point"))}};
		auto *sequence = new PlcChannelSequence(a1, 0, symbols, diagram, {300, 300}, true);
		QSignalSpy finished(sequence, &PlcChannelSequence::finished);
		QVERIFY(sequence->start());
		click(diagram, {300, 300});
		QCoreApplication::processEvents();
		QVERIFY(slaveAt(a1, 0));
			// Not straight away: a second click there is no double click
		QCOMPARE(diagram->eventInterface(), nullptr);
		waitForNext();
		click(diagram, {400, 300});
		QCoreApplication::processEvents();
		QVERIFY(slaveAt(a1, 1));
		waitForNext();
		rightClick(diagram);
		QCoreApplication::processEvents();
		QCOMPARE(finished.count(), 1);
		QCOMPARE(finished.first().at(0).toInt(), 2);
			// Given up, not run out: nothing is said to be left out
		QCOMPARE(finished.first().at(1).toInt(), 0);
		QVERIFY(!slaveAt(a1, 2));
		QCOMPARE(diagram->eventInterface(), nullptr);
	}

		/// Without going on, one channel only
	void oneOnly()
	{
		QETProject project;
		Diagram *diagram = project.addNewDiagram();
		Element *a1 = card(project, diagram);
		QVERIFY(a1);
		QETApp::registerProject(&project);
		const auto registered = qScopeGuard([&project]() {QETApp::unregisterProject(&project);});
		QHash<int, ElementsLocation> symbols{
			{int(ElementData::EntreeDigitale), location(project, QStringLiteral("point"))}};
		auto *sequence = new PlcChannelSequence(a1, 2, symbols, diagram, {300, 300}, false);
		QSignalSpy finished(sequence, &PlcChannelSequence::finished);
		QVERIFY(sequence->start());
		click(diagram, {300, 300});
		QCoreApplication::processEvents();
		QVERIFY(slaveAt(a1, 2));
		QCOMPARE(finished.count(), 1);
		QCOMPARE(finished.first().at(0).toInt(), 1);
		QCOMPARE(finished.first().at(1).toInt(), 0);
	}

		/// A card of inputs and outputs: going on takes each type's
		/// symbol; an entry with none is left, and said
	void mixedTypes()
	{
		QETProject project;
		Diagram *diagram = project.addNewDiagram();
		Element *a1 = card(project, diagram);
		QVERIFY(a1);
		ElementData data = a1->elementData();
		auto plc = data.plcMasterData();
		plc.ios[1].type = ElementData::SortieDigitale;
		plc.ios[2].type = ElementData::EntreeAnalogique;
		data.setPlcMasterData(plc);
		a1->setElementData(data);
		QETApp::registerProject(&project);
		const auto registered = qScopeGuard([&project]() {QETApp::unregisterProject(&project);});
		const ElementsLocation point = location(project, QStringLiteral("point"));
		QHash<int, ElementsLocation> symbols{
			{int(ElementData::EntreeDigitale), point},
			{int(ElementData::SortieDigitale), point}};
		auto *sequence = new PlcChannelSequence(a1, 0, symbols, diagram, {300, 300}, true);
		QSignalSpy finished(sequence, &PlcChannelSequence::finished);
		QVERIFY(sequence->start());
		click(diagram, {300, 300});
		QCoreApplication::processEvents();
		waitForNext();
		QVERIFY(diagram->eventInterface());
		click(diagram, {400, 300});
		QCoreApplication::processEvents();
		QVERIFY(slaveAt(a1, 0) && slaveAt(a1, 1));
			// The analogue entry has no symbol: the sequence ends, and says so
		waitForNext();
		QCOMPARE(finished.count(), 1);
		QCOMPARE(finished.first().at(0).toInt(), 2);
		QCOMPARE(finished.first().at(1).toInt(), 1);
		QVERIFY(!slaveAt(a1, 2));
	}

		/// Another tool takes the folio: the sequence ends with it
	void anotherToolEndsIt()
	{
		QETProject project;
		Diagram *diagram = project.addNewDiagram();
		Element *a1 = card(project, diagram);
		QVERIFY(a1);
		QETApp::registerProject(&project);
		const auto registered = qScopeGuard([&project]() {QETApp::unregisterProject(&project);});
		QHash<int, ElementsLocation> symbols{
			{int(ElementData::EntreeDigitale), location(project, QStringLiteral("point"))}};
		QPointer<PlcChannelSequence> sequence =
				new PlcChannelSequence(a1, 0, symbols, diagram, {300, 300}, true);
		QSignalSpy finished(sequence.data(), &PlcChannelSequence::finished);
		QVERIFY(sequence->start());
		diagram->clearEventInterface();
		QCoreApplication::processEvents();
		QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
		QCOMPARE(finished.count(), 1);
		QCOMPARE(finished.first().at(0).toInt(), 0);
		QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
		QVERIFY(!sequence);
	}

		/// A tool the hand took while the next channel waited is not
		/// taken from it
	void toolTakenWhileWaiting()
	{
		QETProject project;
		Diagram *diagram = project.addNewDiagram();
		Element *a1 = card(project, diagram);
		QVERIFY(a1);
		QETApp::registerProject(&project);
		const auto registered = qScopeGuard([&project]() {QETApp::unregisterProject(&project);});
		const ElementsLocation point = location(project, QStringLiteral("point"));
		QHash<int, ElementsLocation> symbols{
			{int(ElementData::EntreeDigitale), point}};
		auto *sequence = new PlcChannelSequence(a1, 0, symbols, diagram, {300, 300}, true);
		QSignalSpy finished(sequence, &PlcChannelSequence::finished);
		QVERIFY(sequence->start());
		click(diagram, {300, 300});
		QCoreApplication::processEvents();
		QVERIFY(slaveAt(a1, 0));
			// Another tool, started while the next channel waits
		auto *other = PlcChannelPlacement::begin(a1, 2, point, diagram, {500, 300}, nullptr);
		QVERIFY(other);
		diagram->setEventInterface(other);
		waitForNext();
		QVERIFY(diagram->eventInterface() == other);
		QVERIFY(!slaveAt(a1, 1));
		QCOMPARE(finished.count(), 1);
		QCOMPARE(finished.first().at(0).toInt(), 1);
	}

		/// The dialog lists the free entries; without a channel symbol
		/// in the collection it asks for one before placing
	void theDialog()
	{
		QETProject project;
		Diagram *diagram = project.addNewDiagram();
		Element *a1 = card(project, diagram);
		QVERIFY(a1);
		PlcChannelDialog dialog(&project);
		auto *tree = dialog.findChild<QTreeWidget *>(QStringLiteral("plcEntries"));
		QVERIFY(tree);
		QCOMPARE(tree->topLevelItemCount(), 1);
		QCOMPARE(tree->topLevelItem(0)->childCount(), 3);
		QCOMPARE(tree->topLevelItem(0)->text(0), QStringLiteral("-A1 (folio 1)"));
		QCOMPARE(tree->currentItem(), tree->topLevelItem(0)->child(0));
		if (!PlcChannelPlacement::librarySymbol(ElementData::EntreeDigitale).exist()) {
			dialog.findChild<QPushButton *>(QStringLiteral("plcPlace"))->click();
			QCOMPARE(dialog.result(), int(QDialog::Rejected));
			QVERIFY(!dialog.card());
		}
	}

		/// The channel symbol the device type of the card names, in a
		/// project which follows the device types; cards by their label
	void theSymbolOfTheDeviceType()
	{
		QETProject project;
		Diagram *diagram = project.addNewDiagram();
		Element *a1 = card(project, diagram);
		QVERIFY(a1);
		DeviceType type;
		type.name = QStringLiteral("CARD-3DI");
		DeviceType::Part part;
		part.role = QStringLiteral("master");
		part.kind = QStringLiteral("plc");
		part.symbols << DeviceType::Symbol {
				QStringLiteral("embed://import/card.elmt"), {}};
		type.parts << part;
		part.role = QStringLiteral("slave");
		part.symbols = {{QStringLiteral("embed://import/point.elmt"), {}}};
		type.parts << part << part << part;
		project.setDeviceType(type);
		DiagramContext info = a1->elementInformations();
		info.addValue(QStringLiteral("device_type"), type.name);
		a1->setElementInformations(info);

		const auto symbol = [a1](ElementData::PlcIOType io) {
			return PlcChannelPlacement::typeSymbol(a1, io);
		};
		project.setFollowDeviceTypes(false);
		QVERIFY(!symbol(ElementData::EntreeDigitale).exist());
		project.setFollowDeviceTypes(true);
		QCOMPARE(symbol(ElementData::EntreeDigitale),
				 location(project, QStringLiteral("point")));
		QVERIFY(!symbol(ElementData::SortieDigitale).exist());

		Element *a10 = card(project, diagram);
		Element *a2 = card(project, diagram);
		info.addValue(QStringLiteral("label"), QStringLiteral("-A10"));
		a10->setElementInformations(info);
		info.addValue(QStringLiteral("label"), QStringLiteral("-A2"));
		a2->setElementInformations(info);
		PlcChannelDialog dialog(&project);
		auto *tree = dialog.findChild<QTreeWidget *>(
					QStringLiteral("plcEntries"));
		QCOMPARE(tree->topLevelItemCount(), 3);
		QCOMPARE(tree->topLevelItem(0)->text(0), QStringLiteral("-A1 (folio 1)"));
		QCOMPARE(tree->topLevelItem(1)->text(0), QStringLiteral("-A2 (folio 1)"));
		dialog.findChild<QPushButton *>(QStringLiteral("plcPlace"))->click();
		QCOMPARE(dialog.result(), int(QDialog::Accepted));
		QCOMPARE(dialog.card(), a1);
		QCOMPARE(dialog.symbols().value(ElementData::EntreeDigitale),
				 location(project, QStringLiteral("point")));
	}

		/// A type whose channels are drawn with several symbols: each entry
		/// with its own
	void eachEntryHasTheSymbolOfItsChannel()
	{
		QETProject project;
		Diagram *diagram = project.addNewDiagram();
		Element *a1 = card(project, diagram);
		QVERIFY(define(project, QStringLiteral("point2"), QStringLiteral("slave"), QStringLiteral("plc")));
		DeviceType type;
		type.name = QStringLiteral("CARD-X");
		DeviceType::Part part;
		part.role = QStringLiteral("master");
		part.kind = QStringLiteral("plc");
		part.symbols << DeviceType::Symbol {QStringLiteral("embed://import/card.elmt"), {}};
		type.parts << part;
		part.role = QStringLiteral("slave");
		part.symbols = {{QStringLiteral("embed://import/point.elmt"), {}}};
		type.parts << part;
		part.symbols = {{QStringLiteral("embed://import/point2.elmt"), {}}};
		type.parts << part << part;
		project.setDeviceType(type);
		DiagramContext info = a1->elementInformations();
		info.addValue(QStringLiteral("device_type"), type.name);
		a1->setElementInformations(info);
		project.setFollowDeviceTypes(true);
		QETApp::registerProject(&project);
		const auto registered = qScopeGuard([&project]() {QETApp::unregisterProject(&project);});

		PlcChannelDialog dialog(&project);
		auto *tree = dialog.findChild<QTreeWidget *>(QStringLiteral("plcEntries"));
		tree->setCurrentItem(tree->topLevelItem(0)->child(2));
		dialog.findChild<QPushButton *>(QStringLiteral("plcPlace"))->click();
		const auto symbols = dialog.entrySymbols();
		QVERIFY(symbols.value(0).toString().endsWith(QLatin1String("/point.elmt")));
		QVERIFY(symbols.value(1).toString().endsWith(QLatin1String("/point2.elmt")));
		QVERIFY(symbols.value(2).toString().endsWith(QLatin1String("/point2.elmt")));

			//And that is what is placed
		auto *sequence = new PlcChannelSequence(a1, dialog.entry(), dialog.symbols(),
												diagram, {300, 300}, false);
		sequence->setEntrySymbols(symbols);
		QVERIFY(sequence->start());
		click(diagram, {300, 300});
		QCoreApplication::processEvents();
		const Element *placed = slaveAt(a1, 2);
		QVERIFY(placed);
		QVERIFY(placed->location().toString().endsWith(QLatin1String("/point2.elmt")));
	}
};

QET_APP_TEST_MAIN(tst_plcchannelplacement)
#include "tst_plcchannelplacement.moc"
