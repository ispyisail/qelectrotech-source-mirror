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
#include "aiassistantsetup.h"

#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

namespace {

QJsonObject environment(const AiAssistantSetup::Paths &paths,
			const QString &workspace,
			bool allow_edit)
{
	QJsonObject env;
	env.insert(QStringLiteral("QET_MCP_WORKSPACE"), QDir::toNativeSeparators(workspace));
	// Without FUSE an AppImage unpacks itself instead of being mounted, and
	// has to be told so at each start. Every run shares that folder:
	// NO_CLEANUP has the server leave it to a QElectroTech still open.
	// (The runtimes of November and December 2026 keep it either way,
	// also when the QElectroTech that made it closes first.)
	if (!paths.appimage.isEmpty() && paths.appimage_extracted) {
		env.insert(QStringLiteral("APPIMAGE_EXTRACT_AND_RUN"), QStringLiteral("1"));
		env.insert(QStringLiteral("NO_CLEANUP"), QStringLiteral("1"));
	}
	if (allow_edit)
		env.insert(QStringLiteral("QET_ENABLE_SCRIPTING"), QStringLiteral("1"));
	return env;
}

/// A TOML basic string: backslashes and quotes escaped.
QString toml(const QString &s)
{
	QString out = s;
	out.replace(QLatin1Char('\\'), QStringLiteral("\\\\"));
	out.replace(QLatin1Char('"'), QStringLiteral("\\\""));
	return QLatin1Char('"') + out + QLatin1Char('"');
}

} // namespace

QList<AiAssistantSetup::Client> AiAssistantSetup::clients()
{
	return {Client::ClaudeDesktop, Client::ClaudeCode, Client::VsCode,
		Client::Cursor, Client::GeminiCli, Client::CodexCli,
		Client::LmStudio};
}

/**
	@brief AiAssistantSetup::appImage
	An AppImage is mounted in a folder of its own at each start and
	unmounted at exit, so a path inside it is no use in a configuration:
	only the AppImage file stays.
	@param application_dir : QCoreApplication::applicationDirPath()
	@param appimage : the APPIMAGE variable, the AppImage file
	@param appdir : the APPDIR variable, the folder it is mounted in
	@return the AppImage this QElectroTech runs from, or an empty string.
	Both variables are inherited by what an AppImage starts, so another
	program's are told apart by the folder. The file may have been moved or
	renamed since: the caller checks that it is still there.
*/
QString AiAssistantSetup::appImage(const QString &application_dir,
				   const QString &appimage,
				   const QString &appdir)
{
	const QString dir = QFileInfo(application_dir).canonicalFilePath();
	const QString root = QFileInfo(appdir).canonicalFilePath();
	if (appimage.isEmpty() || dir.isEmpty() || root.isEmpty()
	    || !dir.startsWith(root + QLatin1Char('/')))
		return QString();
	return QDir::cleanPath(appimage);
}

/**
	@brief AiAssistantSetup::isExtractedAppImage
	@param appdir : the APPDIR variable
	@return whether the AppImage was started with --appimage-extract-and-run,
	which unpacks it in a folder of that name instead of mounting it.
*/
bool AiAssistantSetup::isExtractedAppImage(const QString &appdir)
{
	return QFileInfo(QDir::cleanPath(appdir)).fileName()
			.startsWith(QLatin1String("appimage_extracted_"));
}

/**
	@brief AiAssistantSetup::launcher
	The program in a snap or flatpak only works inside it, and its path is
	not the same outside or after an update.
	@param program : QCoreApplication::applicationFilePath()
	@param snap : the SNAP variable, the folder of the snap
	@param snap_name : the SNAP_INSTANCE_NAME variable
	@param flatpak_id : the FLATPAK_ID variable
	@return the command that starts this QElectroTech from outside, empty
	when it is in neither. Another program's variables may be inherited, so
	the program's path decides.
*/
QStringList AiAssistantSetup::launcher(const QString &program,
				       const QString &snap,
				       const QString &snap_name,
				       const QString &flatpak_id)
{
	if (!snap.isEmpty() && !snap_name.isEmpty()
	    && program.startsWith(snap + QLatin1Char('/')))
		return {QStringLiteral("snap"), QStringLiteral("run"), snap_name};
	if (!flatpak_id.isEmpty() && program.startsWith(QLatin1String("/app/")))
		return {QStringLiteral("flatpak"), QStringLiteral("run"), flatpak_id};
	return {};
}

/**
	@brief AiAssistantSetup::isTranslocated
	macOS starts a downloaded application that was not moved since from a
	temporary read-only copy, so its paths end with this run.
	@param application_dir : QCoreApplication::applicationDirPath()
*/
bool AiAssistantSetup::isTranslocated(const QString &application_dir)
{
	return application_dir.contains(QLatin1String("/AppTranslocation/"));
}

/**
	@brief AiAssistantSetup::configuration
	@return the text to paste into \a client's configuration: JSON for all
	but Codex CLI, which reads TOML. Windows paths come out with native
	separators, escaped as each format requires. From an AppImage, the
	AppImage file is started: the program in it has no lasting path. A snap
	or flatpak is started with its own command.
*/
QString AiAssistantSetup::configuration(Client client,
					const Paths &paths,
					const QString &workspace,
					bool allow_edit)
{
	QStringList arguments = paths.launcher;
	const QString command = !arguments.isEmpty()
			? arguments.takeFirst()
			: QDir::toNativeSeparators(paths.appimage.isEmpty()
						   ? paths.program : paths.appimage);
	arguments << QStringLiteral("--mcp");
	const QJsonObject env = environment(paths, workspace, allow_edit);

	if (client == Client::CodexCli) {
		QString text = QStringLiteral("[mcp_servers.qet]\n");
		text += QStringLiteral("command = ") + toml(command) + QLatin1Char('\n');
		QStringList quoted;
		for (const QString &argument : std::as_const(arguments))
			quoted << toml(argument);
		text += QStringLiteral("args = [") + quoted.join(QStringLiteral(", "))
				+ QStringLiteral("]\n\n");
		text += QStringLiteral("[mcp_servers.qet.env]\n");
		for (auto it = env.constBegin(); it != env.constEnd(); ++it)
			text += it.key() + QStringLiteral(" = ") + toml(it.value().toString()) + QLatin1Char('\n');
		return text;
	}

	QJsonObject server_entry;
	if (client == Client::VsCode || client == Client::Cursor)
		server_entry.insert(QStringLiteral("type"), QStringLiteral("stdio"));
	server_entry.insert(QStringLiteral("command"), command);
	server_entry.insert(QStringLiteral("args"), QJsonArray::fromStringList(arguments));
	server_entry.insert(QStringLiteral("env"), env);

	// VS Code names the list "servers"; every other client, "mcpServers".
	const QString key = client == Client::VsCode ? QStringLiteral("servers")
						      : QStringLiteral("mcpServers");
	const QJsonObject root{{key, QJsonObject{{QStringLiteral("qet"), server_entry}}}};
	return QString::fromUtf8(QJsonDocument(root).toJson(QJsonDocument::Indented));
}
