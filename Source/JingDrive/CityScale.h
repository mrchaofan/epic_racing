#pragma once

#include "Roads.h"
#include <algorithm>
#include <cmath>

namespace jd {
inline Block buildablePlot(Block plot) {
    // Keep the plaza entrances clear before sizing the adjoining buildings.
    for(int i:{0,1}) {
        const Node meetPoint=nodes()[meet(i)];
        if(plot.left<meetPoint.x+25. && plot.right>meetPoint.x-25. &&
           plot.top<meetPoint.y+27. && plot.bottom>meetPoint.y-27.) {
            if(plot.top>meetPoint.y)plot.top=meetPoint.y+27.;
            if(plot.bottom<meetPoint.y)plot.bottom=meetPoint.y-27.;
        }
    }
    return plot;
}

inline bool commercialPlot(const Block& plot) {
    return !plot.oldTown && std::abs((plot.top+plot.bottom)*.5)<520. && (plot.left+plot.right)*.5>-330.;
}

struct CommercialLots {
    static constexpr double facadeLimit=36., passage=9.;
    explicit CommercialLots(const Block& plot)
        : columns(int(std::ceil((plot.right-plot.left)/(facadeLimit+passage)))),
          rows(int(std::ceil((plot.bottom-plot.top)/(facadeLimit+passage)))),
          width((plot.right-plot.left)/columns),depth((plot.bottom-plot.top)/rows) {}
    double facadeWidth() const {return width-passage;}
    double facadeDepth() const {return depth-passage;}
    bool courtyard(int column,int row) const {
        return column>0 && column<columns-1 && row>0 && row<rows-1;
    }
    int columns,rows;
    double width,depth;
};

struct RoadMarkings {
    int lanesPerDirection;
    double edge;
    double divider(int lane) const {return edge*lane/lanesPerDirection;}
};

inline RoadMarkings roadMarkings(double roadWidth,bool mountain) {
    const int lanes=!mountain && roadWidth>=18. ? 3:roadWidth>=14. ? 2:1;
    const double laneWidth=lanes==3 ? 3.25:3.35;
    const double edge=roadWidth*.5-.42;
    return {lanes,mountain ? edge:std::min(edge,lanes*laneWidth)};
}
}
