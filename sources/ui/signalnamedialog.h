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
#ifndef SIGNALNAMEDIALOG_H
#define SIGNALNAMEDIALOG_H

#include <QDialog>

class Element;
class QComboBox;

/**
	@brief The SignalNameDialog class
	Asks the name of a folio report just placed, in a project which
	chains its reports by their label: two reports of one name are then
	linked by themselves. The names still waiting for their other end on
	another folio are listed. Asked when the setting
	QetSettings::askSignalNamePlacingReport() is on.
*/
class SignalNameDialog : public QDialog
{
		Q_OBJECT

	public:
		explicit SignalNameDialog(Element *report, QWidget *parent = nullptr,
								  const QStringList &used = {});
		QString name() const;

			/// Whether placing @p symbol asks its signal name
		static bool asksFor(Element *symbol);
			/// The names on other folios which @p report could go on with,
			/// each once, in the order of the folios
		static QStringList waitingNames(Element *report);
			/// Give @p report the name @p name, in one undo step; false if
			/// it has it already or the name is empty
		static bool give(Element *report, const QString &name);
			/// @return false when Cancel was chosen: nothing more to ask
			/// for a row. @p used gets the name given; the names in it are
			/// not proposed, their reports being linked a moment later
		static bool askFor(Element *report, QWidget *parent = nullptr,
						   QStringList *used = nullptr);

	private:
		QComboBox *m_name = nullptr;
};

#endif // SIGNALNAMEDIALOG_H
