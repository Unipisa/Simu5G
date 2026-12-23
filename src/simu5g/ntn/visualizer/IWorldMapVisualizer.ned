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

package simu5g.ntn.visualizer;

//
// Interface of the modules that show a network on a world map, such as
// ~WorldMapVisualizer. Networks have an optional submodule of this type.
//
moduleinterface IWorldMapVisualizer
{
    parameters:
        @display("i=misc/globe");
}
