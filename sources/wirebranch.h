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
#ifndef WIREBRANCH_H
#define WIREBRANCH_H

#include <QList>
#include <QPointF>

class Terminal;

/**
	@brief The WireBranch struct
	How a wire drawn from a terminal to a point of another wire is made: a
	conductor joins two terminals, so it goes on along the other wire to
	one of its ends.
*/
struct WireBranch
{
		/// The end of the other wire it goes to, nullptr when none can be
	Terminal *terminal = nullptr;
		/// Its way, in scene coordinates, from terminal to terminal
	QList<QPointF> points;
		/// The nearest end of the other wire when the wire can go to
		/// neither: what to tell the reason with
	Terminal *refused = nullptr;
};

/**
	@brief wireBranchAt
	@param from the terminal the wire is drawn from
	@param pos where it is let go, in scene coordinates
	@return the branch of the wire under @a pos, to the nearest of its two
	ends @a from can be linked to; one without terminal if there is none
*/
WireBranch wireBranchAt(Terminal *from, const QPointF &pos);

#endif // WIREBRANCH_H
