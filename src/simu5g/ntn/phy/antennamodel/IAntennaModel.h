#ifndef __SIMU5G_IANTENNAMODEL_H_
#define __SIMU5G_IANTENNAMODEL_H_

#include <cstring>
#include <cmath>

#include <omnetpp.h>

namespace simu5g {

enum class AntennaPolarization {
    NONE,
    LINEAR,
    CIRCULAR
};

enum class AntennaPointingMode {
    TRACK_PEER,
    FIXED
};

inline AntennaPolarization antennaPolarizationFromString(const char *polarization)
{
    if (!strcmp(polarization, "NONE"))
        return AntennaPolarization::NONE;
    if (!strcmp(polarization, "LINEAR"))
        return AntennaPolarization::LINEAR;
    if (!strcmp(polarization, "CIRCULAR"))
        return AntennaPolarization::CIRCULAR;
    throw omnetpp::cRuntimeError("Unknown antenna polarization '%s'", polarization);
}

inline AntennaPointingMode antennaPointingModeFromString(const char *pointingMode)
{
    if (!strcmp(pointingMode, "TRACK_PEER"))
        return AntennaPointingMode::TRACK_PEER;
    if (!strcmp(pointingMode, "FIXED"))
        return AntennaPointingMode::FIXED;
    throw omnetpp::cRuntimeError("Unknown antenna pointing mode '%s'", pointingMode);
}

//
// Interface class for antenna models
//
class IAntennaModel
{
  protected:
    double txPower_ = NAN;     // in dBm, of a resource block
    double txFeederLoss_;      // in dB
    double rxFeederLoss_;      // in dB
    double rxLumpedLoss_;      // in dB
    double noiseFigure_;       // in dB
    double temperature_;        // in K
    AntennaPolarization antennaPolarization_ = AntennaPolarization::NONE;
    AntennaPointingMode pointingMode_ = AntennaPointingMode::TRACK_PEER;
    double boresightAzimuth_ = 0.0;    // in degrees

  public:

    // return the tx power (in dBm) of a resource block with the specified bandwidth (in Hz)
    virtual double getTxPower(double bandwidth) const { return txPower_; }

    // return the tx feeder loss (in dB)
    virtual double getTxFeederLoss() const { return txFeederLoss_; }
    // return the rx feeder loss (in dB)
    virtual double getRxFeederLoss() const { return rxFeederLoss_; }
    // return the rx lumped loss (in dB)
    virtual double getRxLumpedLoss() const { return rxLumpedLoss_; }
    // return the noise figure (in dB)
    virtual double getNoiseFigure() const { return noiseFigure_; }

    // return thermal noise over the specified bandwidth (in dBm)
    virtual double getThermalNoise(double bandwidth) const
    {
        if (temperature_ <= 0.0)
            throw omnetpp::cRuntimeError("IAntennaModel::getThermalNoise - temperature must be positive");
        if (bandwidth <= 0.0)
            throw omnetpp::cRuntimeError("IAntennaModel::getThermalNoise - bandwidth must be positive");

        constexpr double boltzmann = 1.380649e-23; // J/K
        constexpr double wattsToMilliwatts = 1000.0;
        double noiseMilliwatts = boltzmann * temperature_ * bandwidth * wattsToMilliwatts;
        return 10.0 * std::log10(noiseMilliwatts);
    }

    virtual double computeTxGain(double angle = -1.0, double frequency = -1.0)  const = 0;

    // returns the receiving antenna gain (in dBi)
    virtual double computeRxGain(double angle = -1.0, double frequency= -1.0) const = 0;

    virtual AntennaPolarization getAntennaPolarization() const { return antennaPolarization_; }
    virtual AntennaPointingMode getPointingMode() const { return pointingMode_; }
    virtual double getBoresightAzimuth() const { return boresightAzimuth_; }
    virtual double getBoresightElevation() const
    {
        throw omnetpp::cRuntimeError("Antenna model '%s' does not define a ground-frame boresight elevation", omnetpp::opp_typename(typeid(*this)));
    }
    virtual double getOffNadirAngle() const
    {
        throw omnetpp::cRuntimeError("Antenna model '%s' does not define a satellite-frame off-nadir angle", omnetpp::opp_typename(typeid(*this)));
    }
};

}

#endif
