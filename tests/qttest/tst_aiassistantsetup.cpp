/*
	Copyright 2006-2026 The QElectroTech Team
	This file is part of QElectroTech.

	QElectroTech is free software: you can redistribute it and/or modify
	it under the terms of the GNU General Public License as published by
	the Free Software Foundation, either version 2 of the License, or
	(at your option) any later version.

	QElectroTech is distributed in the hope that it will be useful,
	but WITHOUT ANY WARRANTY; without even the implied warranty of
	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
	GNU General Public License for more details.

	You should have received a copy of the GNU General Public License
	along with QElectroTech. If not, see <http://www.gnu.org/licenses/>.
*/
#include "ui/aiassistantsetup.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QtTest>

using AiAssistantSetup::Client;

class TestAiAssistantSetup : public QObject
{
	Q_OBJECT

	static void touch(const QString &path)
	{
		QDir().mkpath(QFileInfo(path).absolutePath());
		QFile f(path);
		QVERIFY(f.open(QIODevice::WriteOnly));
	}

	static AiAssistantSetup::Paths windowsPaths()
	{
		AiAssistantSetup::Paths p;
		p.program = QStringLiteral("C:\\Program Files\\QElectroTech\\bin\\QElectroTech.exe");
		return p;
	}

	static QJsonObject entry(Client client, const AiAssistantSetup::Paths &p, bool edit)
	{
		const QByteArray text = AiAssistantSetup::configuration(
			client, p, QStringLiteral("D:\\Drawings"), edit).toUtf8();
		QJsonParseError error;
		const QJsonDocument doc = QJsonDocument::fromJson(text, &error);
		if (error.error != QJsonParseError::NoError)
			qWarning() << error.errorString() << text;
		const QString key = client == Client::VsCode ? QStringLiteral("servers")
							      : QStringLiteral("mcpServers");
		return doc.object().value(key).toObject().value(QStringLiteral("qet")).toObject();
	}

	private slots:
		void appImageIsItsOwnOnly()
		{
			QTemporaryDir tmp;
			const QString file = tmp.filePath(QStringLiteral("QElectroTech.AppImage"));
			const QString mount = tmp.filePath(QStringLiteral(".mount_QEl"));
			const QString bin = mount + QStringLiteral("/usr/bin");
			touch(file);
			QDir().mkpath(bin);
			QDir().mkpath(tmp.filePath(QStringLiteral(".mount_QElOther/usr/bin")));
			QCOMPARE(AiAssistantSetup::appImage(bin, file, mount), QDir::cleanPath(file));
			// started from another AppImage's terminal, whose variables it inherits
			QVERIFY(AiAssistantSetup::appImage(QStringLiteral("/usr/bin"), file, mount).isEmpty());
			QVERIFY(AiAssistantSetup::appImage(
				tmp.filePath(QStringLiteral(".mount_QElOther/usr/bin")), file, mount).isEmpty());
			// an unpacked AppImage, and no AppImage at all
			QVERIFY(AiAssistantSetup::appImage(bin, QString(), mount).isEmpty());
			QVERIFY(AiAssistantSetup::appImage(bin, file, QString()).isEmpty());
			// moved since: still named, so the caller can tell it from no AppImage
			const QString gone = tmp.filePath(QStringLiteral("gone.AppImage"));
			QCOMPARE(AiAssistantSetup::appImage(bin, gone, mount), QDir::cleanPath(gone));
		}

		void appImageConfigurationNamesNoMountedPath()
		{
			AiAssistantSetup::Paths p;
			p.program = QStringLiteral("/tmp/.mount_QEl/usr/bin/qelectrotech");
			p.appimage = QStringLiteral("/home/me/QElectroTech.AppImage");
			for (Client c : AiAssistantSetup::clients()) {
				const QString text = AiAssistantSetup::configuration(c, p, QStringLiteral("/home/me/d"), true);
				QVERIFY2(!text.contains(QStringLiteral(".mount_")), qPrintable(text));
				QVERIFY(text.contains(QStringLiteral("QET_MCP_WORKSPACE")));
				QVERIFY(text.contains(QStringLiteral("QET_ENABLE_SCRIPTING")));
			}
			const QJsonObject e = entry(Client::ClaudeCode, p, false);
			const QString file = QDir::toNativeSeparators(p.appimage);
			QCOMPARE(e.value(QStringLiteral("command")).toString(), file);
			QCOMPARE(e.value(QStringLiteral("args")).toArray(), QJsonArray{QStringLiteral("--mcp")});
			const QString t = AiAssistantSetup::configuration(Client::CodexCli, p, QStringLiteral("/d"), false);
			QVERIFY(t.contains(QStringLiteral("command = \"%1\"\nargs = [\"--mcp\"]")
				.arg(QString(file).replace(QLatin1Char('\\'), QLatin1String("\\\\")))));
		}

		void extractedAppImageSaysSo()
		{
			QVERIFY(AiAssistantSetup::isExtractedAppImage(QStringLiteral("/tmp/appimage_extracted_caef4a")));
			QVERIFY(AiAssistantSetup::isExtractedAppImage(QStringLiteral("/tmp/appimage_extracted_caef4a/")));
			QVERIFY(!AiAssistantSetup::isExtractedAppImage(QStringLiteral("/tmp/.mount_QElabc")));
			QVERIFY(!AiAssistantSetup::isExtractedAppImage(QString()));
			AiAssistantSetup::Paths p;
			p.program = QStringLiteral("x");
			p.appimage = QStringLiteral("/home/me/QElectroTech.AppImage");
			const QString name = QStringLiteral("APPIMAGE_EXTRACT_AND_RUN");
			QVERIFY(!AiAssistantSetup::configuration(Client::Cursor, p, QStringLiteral("/d"), false).contains(name));
			p.appimage_extracted = true;
			QCOMPARE(entry(Client::Cursor, p, false).value(QStringLiteral("env")).toObject()
				 .value(QStringLiteral("NO_CLEANUP")).toString(), QStringLiteral("1"));
			QVERIFY(AiAssistantSetup::configuration(Client::Cursor, p, QStringLiteral("/d"), false).contains(name));
			// not for an install that is no AppImage
			p.appimage.clear();
			QVERIFY(!AiAssistantSetup::configuration(Client::Cursor, p, QStringLiteral("/d"), false).contains(name));
		}

		void snapAndFlatpakAreStartedFromOutside()
		{
			const QString snap = QStringLiteral("/snap/qelectrotech/2281");
			const QString in_snap = snap + QStringLiteral("/usr/bin/qelectrotech");
			const QString name = QStringLiteral("qelectrotech");
			const QString id = QStringLiteral("org.qelectrotech.QElectroTech");
			QCOMPARE(AiAssistantSetup::launcher(in_snap, snap, name, QString()).join(QLatin1Char(' ')),
				 QStringLiteral("snap run qelectrotech"));
			QCOMPARE(AiAssistantSetup::launcher(QStringLiteral("/app/bin/qelectrotech"),
				 QString(), QString(), id).join(QLatin1Char(' ')),
				 QStringLiteral("flatpak run org.qelectrotech.QElectroTech"));
			// an installed one, started from another snap's terminal
			QVERIFY(AiAssistantSetup::launcher(QStringLiteral("/usr/bin/qelectrotech"),
				 QStringLiteral("/snap/code/1"), QStringLiteral("code"), id).isEmpty());

			AiAssistantSetup::Paths p;
			p.program = in_snap;
			p.launcher = AiAssistantSetup::launcher(in_snap, snap, name, QString());
			const QJsonObject e = entry(Client::ClaudeCode, p, false);
			QCOMPARE(e.value(QStringLiteral("command")).toString(), QStringLiteral("snap"));
			QCOMPARE(e.value(QStringLiteral("args")).toArray(),
				 (QJsonArray{QStringLiteral("run"), name, QStringLiteral("--mcp")}));
			QVERIFY(AiAssistantSetup::configuration(Client::CodexCli, p, QStringLiteral("/d"), false)
				.contains(QStringLiteral("command = \"snap\"\nargs = [\"run\", \"qelectrotech\", \"--mcp\"]")));
		}

		void translocatedAppIsRecognised()
		{
			QVERIFY(AiAssistantSetup::isTranslocated(QStringLiteral(
				"/private/var/folders/ab/c/T/AppTranslocation/1234-5678/d/QElectroTech.app/Contents/MacOS")));
			QVERIFY(!AiAssistantSetup::isTranslocated(QStringLiteral(
				"/Applications/QElectroTech.app/Contents/MacOS")));
		}

		void everyJsonClientGetsValidJson()
		{
			for (Client c : AiAssistantSetup::clients()) {
				if (c == Client::CodexCli)
					continue;
				const QJsonObject e = entry(c, windowsPaths(), false);
				QVERIFY2(!e.isEmpty(), qPrintable(QString::number(int(c))));
				// Backslashes survive: parsing the text gives the path back.
				QCOMPARE(e.value(QStringLiteral("command")).toString(), windowsPaths().program);
				QCOMPARE(e.value(QStringLiteral("args")).toArray(), QJsonArray{QStringLiteral("--mcp")});
				const QJsonObject env = e.value(QStringLiteral("env")).toObject();
				QCOMPARE(env.value(QStringLiteral("QET_MCP_WORKSPACE")).toString(), QStringLiteral("D:\\Drawings"));
				const bool typed = c == Client::VsCode || c == Client::Cursor;
				QCOMPARE(e.contains(QStringLiteral("type")), typed);
			}
		}

		void editingIsOffUnlessAllowed()
		{
			for (Client c : AiAssistantSetup::clients()) {
				const QString off = AiAssistantSetup::configuration(c, windowsPaths(), QStringLiteral("D:\\x"), false);
				const QString on = AiAssistantSetup::configuration(c, windowsPaths(), QStringLiteral("D:\\x"), true);
				QVERIFY(!off.contains(QStringLiteral("QET_ENABLE_SCRIPTING")));
				QVERIFY(on.contains(QStringLiteral("QET_ENABLE_SCRIPTING")));
			}
		}

		void codexGetsEscapedToml()
		{
			const QString t = AiAssistantSetup::configuration(
				Client::CodexCli, windowsPaths(), QStringLiteral("D:\\Drawings"), true);
			QVERIFY(t.startsWith(QStringLiteral("[mcp_servers.qet]\n")));
			QVERIFY(t.contains(QStringLiteral("command = \"C:\\\\Program Files\\\\QElectroTech\\\\bin\\\\QElectroTech.exe\"\nargs = [\"--mcp\"]")));
			QVERIFY(t.contains(QStringLiteral("[mcp_servers.qet.env]\n")));
			QVERIFY(t.contains(QStringLiteral("QET_MCP_WORKSPACE = \"D:\\\\Drawings\"")));
			QVERIFY(t.contains(QStringLiteral("QET_ENABLE_SCRIPTING = \"1\"")));
		}
};

QTEST_GUILESS_MAIN(TestAiAssistantSetup)
#include "tst_aiassistantsetup.moc"
