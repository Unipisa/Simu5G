//
//                  Simu5G
//
// Copyright (C) 2012-2021 Giovanni Nardini, Giovanni Stea, Antonio Virdis et al. (University of Pisa)
// Copyright (C) 2022-2026 Giovanni Nardini, Giovanni Stea et al. (University of Pisa)
//
// This file is part of a software released under the license included in file
// "license.pdf". Please read LICENSE and README files before using it.
// The above files and the present reference are part of the software itself,
// and cannot be removed from it.
//

#ifndef _ANTENNAPOINTING_H_
#define _ANTENNAPOINTING_H_

#include <inet/common/geometry/common/Coord.h>
#include <inet/common/geometry/common/GeographicCoordinateSystem.h>

#include "simu5g/ntn/phy/antennamodel/IAntennaModel.h"

namespace simu5g {

/**
 * The angle between the boresight of an antenna and the direction of its peer, in degrees, between
 * 0 and 90; 0 for an antenna that tracks its peer. Positions are ECEF.
 *
 * The boresight of a ground antenna is given by its azimuth and elevation in the local horizontal
 * frame, that of a satellite's antenna by the off-nadir angle and the azimuth around the nadir axis.
 */
double computeGroundAntennaOffAxisAngle(const IAntennaModel& antenna, const inet::Coord& positionEcef,
        const inet::GeoCoord& positionWgs84, const inet::Coord& peerEcef);
double computeSatelliteAntennaOffAxisAngle(const IAntennaModel& antenna, const inet::Coord& positionEcef, const inet::Coord& peerEcef);

} // namespace simu5g

#endif
