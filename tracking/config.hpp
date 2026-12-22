#ifndef CONFIG_HPP
#define CONFIG_HPP

enum class AssociationMethod {
    Greedy, 
    Hungarian
};

struct TrackerConfig {
    // Inclusive maximum squared distance, applied by both association methods.
    double maxAssociationDistanceSquared = 1000.0;

    // Weight given to the previous velocity estimate
    double velocitySmoothing = 0.7;

    // Confirm after this many consecutive observations, including birth.
    int minConsecutiveHits = 3;

    // Tentative tracks expire when consecutive misses exceed this limit.
    int tentativeMaxMissedFrames = 0;

    // Confirmed tracks expire when consecutive misses exceed this limit.
    int maxMissedFrames = 3;
    
    AssociationMethod associationMethod = AssociationMethod::Hungarian;
};

#endif
