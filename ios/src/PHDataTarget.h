#pragma once
#import <Foundation/Foundation.h>
#include "PHTargetGenerated.h"

// Data-only compatibility for validated schema-1 profiles, plans and decoded
// account deck records. This must never be used to identify a running game or
// authorize a native read/write; those require the exact current runtime gate.
static inline BOOL PHDataTargetIsSupported(id target) {
    if (![target isKindOfClass:NSString.class]) return NO;
    for (size_t i = 0; i < PHCompatibleDataTargetCount; ++i)
        if ([target isEqualToString:@(PHCompatibleDataTargets[i])]) return YES;
    return NO;
}
