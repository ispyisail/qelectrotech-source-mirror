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
#include "wirebranch.h"

#include "diagram.h"
#include "qetgraphicsitem/conductor.h"
#include "qetgraphicsitem/terminal.h"

#include <QLineF>

#include <algorithm>

namespace {
		/// How far from a wire it still is let go on it
	constexpr qreal reach = 5;

	/**
		@return the point of the stretch @a a - @a b nearest to @a pos; the
		one straight before the terminal at @a dock if that is as near, so
		that the branch has no small step in it
	*/
	QPointF pointOn(const QPointF &a, const QPointF &b, const QPointF &pos,
					const QPointF &dock)
	{
		const auto foot = [&a, &b](const QPointF &p) {
			const QPointF d = b - a;
			const qreal length = QPointF::dotProduct(d, d);
			if (qFuzzyIsNull(length))
				return a;
			return a + d * qBound(
						0., QPointF::dotProduct(p - a, d) / length, 1.);
		};
		const QPointF straight = foot(dock);
		return QLineF(straight, pos).length() <= reach ? straight : foot(pos);
	}

		/// The way from @a dock to @a target on a stretch of a wire
	QList<QPointF> wayTo(const QPointF &dock, Qet::Orientation orientation,
						 const QPointF &target, bool stretch_is_upright)
	{
		if (qFuzzyIsNull(dock.x() - target.x())
				|| qFuzzyIsNull(dock.y() - target.y()))
			return {dock, target};
		const bool leaves_upright =
				orientation == Qet::North || orientation == Qet::South;
			//It meets the other wire at a right angle
		if (leaves_upright == stretch_is_upright)
			return {dock,
					leaves_upright ? QPointF(dock.x(), target.y())
								   : QPointF(target.x(), dock.y()),
					target};
		const QPointF middle = (dock + target) / 2;
		if (leaves_upright)
			return {dock, {dock.x(), middle.y()},
					{target.x(), middle.y()}, target};
		return {dock, {middle.x(), dock.y()},
				{middle.x(), target.y()}, target};
	}

	qreal lengthOf(const QList<QPointF> &points)
	{
		qreal length = 0;
		for (int i = 1; i < points.size(); ++i)
			length += QLineF(points.at(i - 1), points.at(i)).length();
		return length;
	}
}

WireBranch wireBranchAt(Terminal *from, const QPointF &pos)
{
	Diagram *diagram = from ? from->diagram() : nullptr;
	if (!diagram)
		return {};

	const QPointF dock = from->dockConductor();
	Conductor *wire = nullptr;
	QList<QPointF> points;
	QPointF target;
	int stretch = 0;
	qreal nearest = reach;
	const QList<Conductor *> wires = diagram->conductors();
	for (Conductor *candidate : wires) {
		const QList<QPointF> way = candidate->scenePoints();
		for (int i = 1; i < way.size(); ++i) {
			const QPointF point = pointOn(way.at(i - 1), way.at(i), pos, dock);
			const qreal distance = QLineF(point, pos).length();
			if (distance > nearest || (wire && distance == nearest))
				continue;
			nearest = distance;
			wire = candidate;
			points = way;
			target = point;
			stretch = i;
		}
	}
	if (!wire)
		return {};

	const QPointF a = points.at(stretch - 1), b = points.at(stretch);
	const QList<QPointF> start = wayTo(
				dock, from->orientation(), target,
				qAbs(a.x() - b.x()) < qAbs(a.y() - b.y()));

		//The two ways on, from the branch to each end of the wire
	QList<QPointF> to_start = points.mid(0, stretch);
	std::reverse(to_start.begin(), to_start.end());
	QList<WireBranch> ways {{wire->terminal1, to_start},
							{wire->terminal2, points.mid(stretch)}};
	if (lengthOf(QList<QPointF>{target} + ways.at(1).points)
			< lengthOf(QList<QPointF>{target} + ways.at(0).points))
		ways.swapItemsAt(0, 1);

	for (const WireBranch &way : std::as_const(ways)) {
		if (!from->canBeLinkedTo(way.terminal))
			continue;
		WireBranch branch {way.terminal, start};
		for (const QPointF &point : way.points)
			if (point != branch.points.last())
				branch.points << point;
		return branch;
	}
	return {};
}
