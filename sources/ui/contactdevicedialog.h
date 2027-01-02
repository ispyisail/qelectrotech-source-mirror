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
#ifndef CONTACTDEVICEDIALOG_H
#define CONTACTDEVICEDIALOG_H

#include <QDialog>
#include <QPointer>

class Element;
class LinkSingleElementWidget;

/**
	@brief The ContactDeviceDialog class
	Asks which device a contact just placed belongs to
	(QetSettings::askDevicePlacingContact()), with the same field and list
	as the properties of the contact.
*/
class ContactDeviceDialog : public QDialog
{
		Q_OBJECT

	public:
		explicit ContactDeviceDialog(Element *contact,
									 QWidget *parent = nullptr);

		static bool asksFor(Element *symbol);
			/// @return false when Cancel was chosen: nothing more to ask
			/// for a row
		static bool askFor(Element *contact, QWidget *parent = nullptr);

		void accept() override;

	private:
		QPointer<Element> m_contact;
		LinkSingleElementWidget *m_device = nullptr;
};

#endif // CONTACTDEVICEDIALOG_H
