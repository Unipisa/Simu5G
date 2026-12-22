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

#include "simu5g/ntn/phy/antennamodel/AntennaPointing.h"

#include <algorithm>
#include <cmath>

#include <inet/common/INETMath.h>

namespace simu5g {

using namespace omnetpp;
using inet::Coord;
using inet::math::deg2rad;
using inet::math::rad2deg;

static Coord unitVector(const Coord& vector, const char *what)
{
    double length = vector.length();
    if (length <= 1e-9)
        throw cRuntimeError("Cannot compute the pointing of an antenna: its %s vector has zero length", what);
    return vector / length;
}

static double angleBetween(const Coord& boresight, const Coord& lineOfSight)
{
    double cosine = unitVector(boresight, "boresight") * lineOfSight;
    double angle = rad2deg(std::acos(std::max(-1.0, std::min(1.0, cosine))));
    return std::max(0.0, std::min(90.0, angle));
}

double computeGroundAntennaOffAxisAngle(const IAntennaModel& antenna, const Coord& positionEcef,
        const inet::GeoCoord& positionWgs84, const Coord& peerEcef)
{
    if (antenna.getPointingMode() == AntennaPointingMode::TRACK_PEER)
        return 0.0;

    // the local East-North-Up frame
    double latitude = deg2rad(positionWgs84.latitude.get());
    double longitude = deg2rad(positionWgs84.longitude.get());
    Coord east(-std::sin(longitude), std::cos(longitude), 0.0);
    Coord north(-std::sin(latitude) * std::cos(longitude), -std::sin(latitude) * std::sin(longitude), std::cos(latitude));
    Coord up(std::cos(latitude) * std::cos(longitude), std::cos(latitude) * std::sin(longitude), std::sin(latitude));

    double azimuth = deg2rad(antenna.getBoresightAzimuth());
    double elevation = deg2rad(antenna.getBoresightElevation());
    Coord boresight = east * (std::cos(elevation) * std::sin(azimuth))
        + north * (std::cos(elevation) * std::cos(azimuth))
        + up * std::sin(elevation);
    return angleBetween(boresight, unitVector(peerEcef - positionEcef, "line-of-sight"));
}

double computeSatelliteAntennaOffAxisAngle(const IAntennaModel& antenna, const Coord& positionEcef, const Coord& peerEcef)
{
    if (antenna.getPointingMode() == AntennaPointingMode::TRACK_PEER)
        return 0.0;

    // the satellite's frame: nadir is toward the center of the Earth, east and north span the
    // plane orthogonal to it
    Coord radialUp = unitVector(positionEcef, "radial");
    Coord east = Coord::Z_AXIS % radialUp;
    if (east.length() <= 1e-9) // above a pole
        east = Coord::Y_AXIS % radialUp;
    east = unitVector(east, "east");
    Coord north = unitVector(radialUp % east, "north");

    double offNadir = deg2rad(antenna.getOffNadirAngle());
    double azimuth = deg2rad(antenna.getBoresightAzimuth());
    Coord azimuthDirection = north * std::cos(azimuth) + east * std::sin(azimuth);
    Coord boresight = -radialUp * std::cos(offNadir) + azimuthDirection * std::sin(offNadir);
    return angleBetween(boresight, unitVector(peerEcef - positionEcef, "line-of-sight"));
}

} // namespace simu5g
