// SPDX-License-Identifier: GPL-2.0-or-later
#include "ElementsCollection/elementslocation.h"
#include "ElementsCollection/xmlelementcollection.h"
#include "cable/cable.h"
#include "diagram.h"
#include "factory/elementfactory.h"
#include "properties/xrefproperties.h"
#include "qetapptest.h"
#include "qetgraphicsitem/conductor.h"
#include "qetgraphicsitem/crossrefitem.h"
#include "qetgraphicsitem/dynamicelementtextitem.h"
#include "qetgraphicsitem/element.h"
#include "qetgraphicsitem/terminal.h"
#include "qetproject.h"
#include "qetresult.h"
#include "titleblock/templatescollection.h"
#include "titleblockproperties.h"

#include <QDomDocument>
#include <QImage>
#include <QPainter>
#include <QTemporaryDir>
#include <QUuid>
#include <QtTest>

/**
	What a project of several folios relies on without thinking about it:
	the title block of a new folio, the folio numbers in it, the size of a
	wire, the length and the cores of a cable, and the contact table under
	a coil when one of its contacts moves.
*/
class tst_sheetandcablebasics : public QObject
{
	Q_OBJECT

	static QString field(Diagram *folio, const char *name)
	{
		return folio->border_and_titleblock.titleblockInformation()
				.value(QLatin1String(name)).toString();
	}

	static QString define(QETProject &project, const QString &link_type)
	{
		const QString kind = link_type == QLatin1String("slave")
				? QStringLiteral("<kindInformation name=\"type\">simple</kindInformation>"
								 "<kindInformation name=\"state\">NO</kindInformation>")
				: QStringLiteral("<kindInformation name=\"type\">coil</kindInformation>");
		QDomDocument document;
		document.setContent(QStringLiteral(
			"<definition type=\"element\" link_type=\"%1\" width=\"20\" height=\"20\" hotspot_x=\"10\" hotspot_y=\"10\">"
			"<uuid uuid=\"%2\"/><names><name lang=\"en\">%1</name></names>"
			"<kindInformations>%3</kindInformations>"
			"<description><line x1=\"0\" y1=\"-10\" x2=\"0\" y2=\"10\"/>"
			"<terminal x=\"0\" y=\"-10\" orientation=\"n\" uuid=\"%4\"/>"
			"<terminal x=\"0\" y=\"10\" orientation=\"s\" uuid=\"%5\"/>"
			"</description></definition>")
				.arg(link_type, QUuid::createUuid().toString(), kind,
					 QUuid::createUuid().toString(), QUuid::createUuid().toString()));
		project.embeddedElementCollection()->addElementDefinition(
					QStringLiteral("import"), link_type, document.documentElement());
		return QStringLiteral("embed://import/%1.elmt").arg(link_type);
	}

	static Element *place(Diagram *folio, const QString &location, QPointF pos)
	{
		int state = 0;
		Element *element = ElementFactory::Instance()->createElement(
					ElementsLocation(location, folio->project()), nullptr, &state);
		if (state || !element) return nullptr;
		folio->addItem(element);
		element->setPos(pos);
		return element;
	}

	static QImage picture(QGraphicsItem *item)
	{
		const QRectF area = item->boundingRect();
		QImage image(area.size().toSize() * 4, QImage::Format_ARGB32);
		image.fill(Qt::white);
		QPainter painter(&image);
		painter.scale(4, 4);
		painter.translate(-area.topLeft());
		QStyleOptionGraphicsItem option;
		item->paint(&painter, &option, nullptr);
		return image;
	}

  private slots:
	void initTestCase() {QETProject::setBackupEnabled(false);}

	void aNewFolioTakesTheTitleBlockOfTheProject()
	{
		QETProject project;
		for (const char *name : {"company", "cover"}) {
			QDomDocument own;
			own.setContent(QStringLiteral(
				"<titleblocktemplate name=\"%1\"><grid rows=\"25;\" cols=\"100;\">"
				"<field row=\"0\" col=\"0\" name=\"author\"><value><translation lang=\"en\">%author</translation></value></field>"
				"</grid></titleblocktemplate>").arg(QLatin1String(name)));
			QVERIFY(project.embeddedTitleBlockTemplatesCollection()
					->setTemplateXmlDescription(QLatin1String(name), own.documentElement()));
		}
		TitleBlockProperties block = project.defaultTitleBlockProperties();
		block.collection = QET::QetCollection::Embedded;
		block.author = QStringLiteral("A. Drawer");
		block.filename = QStringLiteral("PUMP-1");
		block.template_name = QStringLiteral("company");
		block.useDate = TitleBlockProperties::CurrentDate;
		project.setDefaultTitleBlockProperties(block);
		Diagram *first = project.addNewDiagram();
		Diagram *second = project.addNewDiagram();
		for (Diagram *folio : {first, second}) {
			QCOMPARE(field(folio, "author"), QStringLiteral("A. Drawer"));
			QCOMPARE(field(folio, "filename"), QStringLiteral("PUMP-1"));
			const TitleBlockProperties own = folio->border_and_titleblock.exportTitleBlock();
			QCOMPARE(own.template_name, QStringLiteral("company"));
			QCOMPARE(own.finalDate(), QDate::currentDate());
		}

			//One folio with another title block leaves the others
		TitleBlockProperties other = second->border_and_titleblock.exportTitleBlock();
		other.template_name = QStringLiteral("cover");
		second->border_and_titleblock.importTitleBlock(other);
		QCOMPARE(first->border_and_titleblock.exportTitleBlock().template_name, QStringLiteral("company"));
		QCOMPARE(second->border_and_titleblock.exportTitleBlock().template_name, QStringLiteral("cover"));
	}

	void folioNumbersFillThemselvesIn()
	{
		QETProject project;
		TitleBlockProperties block = project.defaultTitleBlockProperties();
		block.folio = QStringLiteral("%id/%total");
		project.setDefaultTitleBlockProperties(block);
		Diagram *first = project.addNewDiagram();
		Diagram *second = project.addNewDiagram();
		QCOMPARE(field(first, "folio"), QStringLiteral("1/2"));
		QCOMPARE(field(second, "folio"), QStringLiteral("2/2"));
		QCOMPARE(field(first, "next-folio-num"), QStringLiteral("2/2"));
		QCOMPARE(field(second, "next-folio-num"), QString());

		Diagram *third = project.addNewDiagram();
		QCOMPARE(field(first, "folio"), QStringLiteral("1/3"));
		QCOMPARE(field(second, "next-folio-num"), QStringLiteral("3/3"));
		QCOMPARE(field(third, "previous-folio-num"), QStringLiteral("2/3"));
		QCOMPARE(field(third, "next-folio-num"), QString());
	}

	void wireSizeAndCableLengthAreSaved()
	{
		QTemporaryDir dir;
		QVERIFY(dir.isValid());
		const QString path = dir.filePath(QStringLiteral("basics.qet"));
		{
			QETProject project;
			Diagram *folio = project.addNewDiagram();
			const QString symbol = define(project, QStringLiteral("simple"));
			Element *top = place(folio, symbol, QPointF(100, 100));
			Element *bottom = place(folio, symbol, QPointF(100, 300));
			QVERIFY(top && bottom);
			auto *wire = new Conductor(top->terminals().at(1), bottom->terminals().at(0));
			folio->addItem(wire);
			ConductorProperties properties = wire->properties();
			properties.m_wire_section = QStringLiteral("2.5");
			wire->setProperties(properties);
			auto *cable = new Cable(&project);
			cable->setDesignation(QStringLiteral("W1"));
			cable->setCoreCount(7);
			cable->setLength(QStringLiteral("12"));
			QVERIFY(project.addCable(cable));
			project.setFilePath(path);
			QVERIFY(project.write().isOk());
		}
		QETProject back(path);
		QCOMPARE(back.state(), QETProject::Ok);
		Diagram *folio = back.folios().first();
		back.buildFolioToShow(folio);
		QCOMPARE(folio->conductors().size(), 1);
		QCOMPARE(folio->conductors().first()->properties().m_wire_section, QStringLiteral("2.5"));
		QCOMPARE(back.cables().size(), 1);
		QCOMPARE(back.cables().first()->length(), QStringLiteral("12"));
	}

	void aTextShowsThePartNumber()
	{
		QETProject project;
		Diagram *folio = project.addNewDiagram();
		Element *element = place(folio, define(project, QStringLiteral("simple")), QPointF(100, 100));
		QVERIFY(element);
		auto *text = new DynamicElementTextItem(element);
		text->setTextFrom(DynamicElementTextItem::ElementInfo);
		text->setInfoName(QStringLiteral("manufacturer_reference"));
		element->addDynamicTextItem(text);
		DiagramContext info = element->elementInformations();
		for (const char *number : {"100-C23KF10", "100-C30KF10"}) {
			info.addValue(QStringLiteral("manufacturer_reference"), QLatin1String(number));
			element->setElementInformations(info);
			QCOMPARE(text->toPlainText(), QLatin1String(number));
		}
	}

	void theNextFreeCoreIsTheLowestOne()
	{
		Cable cable;
		cable.setCoreCount(3);
		for (int number : {0, 1, 2}) {
			QCOMPARE(cable.firstFreeCore(), number);
			CableCore core;
			core.core = number;
			core.conductor = QUuid::createUuid();
			cable.setCore(core);
		}
		QCOMPARE(cable.firstFreeCore(), -1);
		cable.removeCore(1);
		QCOMPARE(cable.firstFreeCore(), 1);
	}

	void theContactTableFollowsAContactMoved()
	{
		QETProject project;
		Diagram *first = project.addNewDiagram();
		Diagram *second = project.addNewDiagram();
		QHash<QString, XRefProperties> xrefs = project.defaultXRefProperties();
		XRefProperties properties = xrefs.value(QStringLiteral("coil"));
		properties.setSnapTo(XRefProperties::Bottom);
		xrefs.insert(QStringLiteral("coil"), properties);
		project.setDefaultXRefProperties(xrefs);
		Element *coil = place(first, define(project, QStringLiteral("master")), QPointF(100, 100));
		Element *contact = place(second, define(project, QStringLiteral("slave")), QPointF(100, 100));
		QVERIFY(coil && contact);
		coil->linkToElement(contact);
		CrossRefItem *table = nullptr;
		for (QGraphicsItem *child : coil->childItems())
			if (auto *item = qgraphicsitem_cast<CrossRefItem *>(child)) table = item;
		QVERIFY(table);

		const QString place_before = table->elementPositionText(contact);
		const QImage before = picture(table);
		contact->setPos(500, 300);
		QVERIFY(table->elementPositionText(contact) != place_before);
			//What is drawn, not only what would be drawn next time
		QTRY_VERIFY(picture(table) != before);
		contact->setPos(100, 100);
		QTRY_COMPARE(picture(table), before);
	}
};

QET_APP_TEST_MAIN(tst_sheetandcablebasics)
#include "tst_sheetandcablebasics.moc"
