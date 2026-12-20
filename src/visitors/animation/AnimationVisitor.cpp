#include "AnimationVisitor.h"
#include <cmath>

AnimationVisitor::AnimationVisitor(double deltaSeconds, const Point& starCenter)
    : m_deltaSeconds(deltaSeconds), m_starCenter(starCenter) {}

void AnimationVisitor::visit(ParametricSphereImpl& impl) const {
    impl.advance(m_deltaSeconds, m_starCenter);
}

void AnimationVisitor::visit(TessellatedSphereImpl& impl) const {
    impl.advance(m_deltaSeconds, m_starCenter);
}
