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
#ifndef AIASSISTANTSETUP_H
#define AIASSISTANTSETUP_H

#include <QList>
#include <QString>
#include <QStringList>

/**
	@brief What an AI assistant needs to start QElectroTech's MCP server
	(qelectrotech --mcp), and the configuration text each assistant expects.

	No widgets and no application object, so it can be tested alone. It
	reads the file system and nothing else: it writes nothing and starts
	nothing. AiAssistantDialog shows its result.
*/
namespace AiAssistantSetup
{
	/// The assistants a configuration can be written for.
	enum class Client {
		ClaudeDesktop,
		ClaudeCode,
		VsCode,
		Cursor,
		GeminiCli,
		CodexCli,
		LmStudio
	};

	QList<Client> clients();

	/// What the assistant starts. An empty program means there is nothing
	/// it could start.
	struct Paths {
		QString program;    ///< this QElectroTech
		QStringList launcher; ///< the command that starts its snap or flatpak
		QString appimage;   ///< the AppImage it runs from, empty when none
		bool appimage_extracted = false; ///< it runs unpacked, without FUSE
	};

	QString appImage(const QString &application_dir,
			 const QString &appimage,
			 const QString &appdir);
	bool isExtractedAppImage(const QString &appdir);
	QStringList launcher(const QString &program,
			     const QString &snap,
			     const QString &snap_name,
			     const QString &flatpak_id);
	bool isTranslocated(const QString &application_dir);

	QString configuration(Client client,
			      const Paths &paths,
			      const QString &workspace,
			      bool allow_edit);
}

#endif // AIASSISTANTSETUP_H
