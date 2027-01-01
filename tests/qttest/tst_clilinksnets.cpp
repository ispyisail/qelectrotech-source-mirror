// SPDX-License-Identifier: GPL-2.0-or-later
// --export-links and --export-nets given an output ending in .xlsx
// (issue #2220): the links list is written as a workbook, as the other
// list exports are since #1990; the nets, which are JSON, are refused
// rather than written as JSON under a name Excel cannot open. Runs the
// real binary on an example project. Also: the links list comes out in
// the same order every run.

#include <QtTest>

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QProcessEnvironment>
#include <QTemporaryDir>
#include "qettesttimeout.h"

class tst_clilinksnets : public QObject
{
	Q_OBJECT

	QTemporaryDir m_dir;
	int m_run = 0;

	struct Result {
		int code = -1;
		QString err;
	};

	Result run(const QStringList &args)
	{
		const QString home = m_dir.filePath(QStringLiteral("home%1").arg(m_run++));
		QDir().mkpath(home);
		QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
		env.insert(QStringLiteral("QT_QPA_PLATFORM"), QStringLiteral("offscreen"));
		env.insert(QStringLiteral("HOME"), home);
		env.insert(QStringLiteral("XDG_CONFIG_HOME"), home + QStringLiteral("/config"));
		env.insert(QStringLiteral("XDG_DATA_HOME"), home + QStringLiteral("/data"));
		QProcess proc;
		proc.setProcessEnvironment(env);
		proc.start(QStringLiteral(QET_TEST_BINARY_PATH),
				   QStringList{QStringLiteral("--common-elements-dir=" QET_ELEMENTS_DIR "/")} + args);
		Result result;
		if (!proc.waitForFinished(QetTest::timeout(300000))) return result;
		result.code = proc.exitCode();
		result.err = QString::fromUtf8(proc.readAllStandardError());
		return result;
	}

	static QByteArray contents(const QString &path)
	{
		QFile file(path);
		if (!file.open(QIODevice::ReadOnly)) return {};
		return file.readAll();
	}

	static QString project()
	{
		return QStringLiteral(QET_EXAMPLES_DIR "/2612_ats_singlephase.qet");
	}

	private slots:
	void initTestCase()
	{
		QVERIFY(m_dir.isValid());
		QVERIFY(QFile::exists(project()));
	}

		//A workbook is a zip holding a worksheet; the CSV stays as it was
	void linksWorkbook()
	{
		const QString xlsx = m_dir.filePath(QStringLiteral("links.xlsx"));
		const Result result = run({QStringLiteral("--export-links"), project(), xlsx});
		QCOMPARE(result.code, 0);
		const QByteArray bytes = contents(xlsx);
		QVERIFY2(bytes.startsWith("PK\x03\x04"), bytes.left(40).constData());
		QVERIFY(bytes.contains("xl/worksheets/sheet1.xml"));

		const QString csv = m_dir.filePath(QStringLiteral("links.csv"));
		QCOMPARE(run({QStringLiteral("--export-links"), project(), csv}).code, 0);
		const QByteArray text = contents(csv);
		QVERIFY2(text.startsWith("element;link_type;linked_to;folio;status\n"),
				 text.left(60).constData());
		QVERIFY(text.count('\n') > 1);
	}

		//The same rows in the same order every run: the scene lists its
		//elements in a different order each time, which the export
		//followed until it sorted them
	void linksSameEveryRun()
	{
		QByteArray first;
		for (int i = 0 ; i < 4 ; ++i) {
			const QString csv = m_dir.filePath(QStringLiteral("same%1.csv").arg(i));
			QCOMPARE(run({QStringLiteral("--export-links"), project(), csv}).code, 0);
			const QByteArray text = contents(csv);
			if (i == 0)
				first = text;
			else
				QCOMPARE(text, first);
		}
	}

		//Refused with a reason, and no file written
	void netsNoWorkbook()
	{
		const QString xlsx = m_dir.filePath(QStringLiteral("nets.xlsx"));
		const Result result = run({QStringLiteral("--export-nets"), project(), xlsx});
		QCOMPARE(result.code, 1);
		QVERIFY2(result.err.contains(QStringLiteral(".xlsx")), qPrintable(result.err));
		QVERIFY(!QFile::exists(xlsx));

		const QString json = m_dir.filePath(QStringLiteral("nets.json"));
		QCOMPARE(run({QStringLiteral("--export-nets"), project(), json}).code, 0);
		QVERIFY(contents(json).trimmed().startsWith('{'));
	}

		//A contact without a label of its own is named after its device,
		//not after its symbol, which every contact of that kind shares
	void netsNameTheDeviceOfAContact()
	{
		const QString path = m_dir.filePath(QStringLiteral("contact.qet"));
		QFile file(path);
		QVERIFY(file.open(QIODevice::WriteOnly));
		const auto symbol = [](const char *name, const char *link) {
			return QStringLiteral("<element name=\"%1.elmt\"><definition type=\"element\" link_type=\"%2\" "
				"width=\"20\" height=\"40\" hotspot_x=\"10\" hotspot_y=\"20\" version=\"0.100\">"
				"<uuid uuid=\"{00000000-0000-0000-0000-0000000000%3}\"/>"
				"<names><name lang=\"en\">Symbol %1</name></names>"
				"<description><line x1=\"0\" y1=\"-10\" x2=\"0\" y2=\"10\"/>"
				"<terminal x=\"0\" y=\"-20\" orientation=\"n\" name=\"13\" uuid=\"{00000000-0000-0000-0000-000000000101}\"/>"
				"<terminal x=\"0\" y=\"20\" orientation=\"s\" name=\"14\" uuid=\"{00000000-0000-0000-0000-000000000102}\"/>"
				"</description></definition></element>")
				.arg(QLatin1String(name), QLatin1String(link),
					 QLatin1String(link) == QLatin1String("master") ? QStringLiteral("a1") : QStringLiteral("a2"));
		};
		const auto placed = [](const char *name, int number, int x, const QString &rest) {
			return QStringLiteral("<element type=\"embed://import/%1.elmt\" uuid=\"{00000000-0000-0000-0000-00000000000%2}\" "
				"x=\"%3\" y=\"100\" z=\"10\" orientation=\"0\">%4</element>")
				.arg(QLatin1String(name)).arg(number).arg(x).arg(rest);
		};
		const QString to = QStringLiteral("<links_uuids><link_uuid uuid=\"{00000000-0000-0000-0000-00000000000%1}\"/></links_uuids>");
		const QString label = QStringLiteral("<elementInformations><elementInformation name=\"label\" show=\"1\">%1</elementInformation></elementInformations>");
		const QString text = QStringLiteral("<project version=\"0.100\" title=\"t\"><diagram order=\"1\" cols=\"10\" rows=\"8\"><elements>")
			+ placed("coil", 1, 100, to.arg(2) + label.arg(QStringLiteral("K1")))
			+ placed("contact", 2, 200, to.arg(1))
			+ placed("contact", 3, 300, label.arg(QStringLiteral("K9")))
			+ QStringLiteral("</elements><conductors>"
				"<conductor element1=\"{00000000-0000-0000-0000-000000000002}\" terminal1=\"{00000000-0000-0000-0000-000000000101}\" "
				"element2=\"{00000000-0000-0000-0000-000000000003}\" terminal2=\"{00000000-0000-0000-0000-000000000101}\" num=\"5\"/>"
				"</conductors></diagram><collection><category name=\"import\"><names><name lang=\"en\">Import</name></names>")
			+ symbol("coil", "master") + symbol("contact", "slave")
			+ QStringLiteral("</category></collection></project>");
		file.write(text.toUtf8());
		file.close();

		const QString json = m_dir.filePath(QStringLiteral("contact.json"));
		QCOMPARE(run({QStringLiteral("--export-nets"), path, json}).code, 0);
		const QJsonArray nets = QJsonDocument::fromJson(contents(json)).object()
				.value(QStringLiteral("list")).toArray();
		QCOMPARE(nets.size(), 1);
		QStringList names;
		for (const QJsonValue &terminal : nets.first().toObject().value(QStringLiteral("terminals")).toArray())
			names << terminal.toObject().value(QStringLiteral("element")).toString();
		names.sort();
		QCOMPARE(names, QStringList({QStringLiteral("K1"), QStringLiteral("K9")}));
	}
};

QTEST_MAIN(tst_clilinksnets)
#include "tst_clilinksnets.moc"
