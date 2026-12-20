// Optional search directions, never release requirements. Every candidate is
// rescored against the original Context before it may replace the retained drag.
struct AttackAlternative {
    PHOrbGoalSet goals{};
    unsigned focus=PHOrbMaxGoals;
    double priority=0; // Exploration heuristic, not predicted damage.
    unsigned stepLimit=PHOrbMaxSteps;
    bool masterRainbow=false;
    bool longMatchShape=false;
    bool comboRefinement=false;
};

bool AttackAlternativesEligible(const Context &context, const PHOrbSolveOptions &options) {
    return options.recoveryPasses && options.fishCell<0 && context.attack.roster.known &&
        context.fixedBoard.mode==PHOrbFixedBoardMode::Normal && !context.fixedBoard.unmatchableRecoveryColors &&
        !context.activity.firstWaveOnly && !context.activity.preparation && !context.activity.colors &&
        !context.activity.comboPriority;
}

bool HasExactGroupGoal(const PHOrbGoalSet &goals) {
    return std::any_of(goals.items,goals.items+goals.count,[](const PHOrbGoal &goal) {
        return goal.kind==PHOrbGoalExact;
    });
}

bool AttackAlternativeGoals(const Context &context, PHOrbGoal target, AttackAlternative &out, bool masterRainbow=false) {
    out.goals=context.goals; out.focus=out.goals.count;
    const unsigned needed=Needed(target,context.width,context.height);
    // A stronger clause may replace only one condition it logically implies.
    // Otherwise append it, or skip when all six slots are already occupied.
    for (unsigned i=0;i<context.goals.count;++i) {
        const auto &g=context.goals.items[i];
        if (g.kind==target.kind && g.colors==target.colors && g.length==target.length) {
            const bool firstWaveRefinement=(g.kind==PHOrbGoalCombo && !context.goals.comboFirstWave) ||
                ((g.kind==PHOrbGoalColors || g.kind==PHOrbGoalMatch) && !context.goals.bonusFirstWave && !masterRainbow);
            if (g.count>=target.count) {
                if (!firstWaveRefinement && !masterRainbow) return false;
                target.count=g.count;
            }
            out.focus=i; break;
        }
        if (g.kind==PHOrbGoalCombo && target.kind==PHOrbGoalCombo && g.count<=target.count) out.focus=i;
        if (!target.colors || (target.colors&~g.colors) || g.count>target.count) continue;
        if (g.kind==PHOrbGoalMatch && target.kind!=PHOrbGoalColors && target.kind!=PHOrbGoalCombo && needed>=g.length)
            out.focus=i;
        if (g.kind==PHOrbGoalExact && RemovedGroupShape(target.kind) && needed==g.length) out.focus=i;
        if (g.kind==PHOrbGoalColors && target.kind==PHOrbGoalColors && g.count<=target.count) out.focus=i;
    }
    if (out.focus==out.goals.count) {
        if (out.goals.count==PHOrbMaxGoals) return false;
        ++out.goals.count;
    }
    out.goals.items[out.focus]=target;
    // Ordinary factors credit the first removal. Awakening 141 alone permits
    // accumulated existing-orb colors, without relaxing any original clause.
    if (target.kind==PHOrbGoalCombo) out.goals.comboFirstWave=true;
    if (!masterRainbow && (target.kind==PHOrbGoalColors || target.kind==PHOrbGoalMatch)) out.goals.bonusFirstWave=true;
    return PHOrbGoalsValid(&out.goals);
}

bool LongRowWithHearts(const Context &context,const PHOrbEvaluation &retained,PHOrbGoalSet &paired) {
    uint8_t rowColors=0;
    for (unsigned c=0;c<5;++c) {
        if (!retained.rowGroups[c] || context.attack.roster.rowBonus[c]<=0) continue;
        for (unsigned g=0;g<context.goals.count;++g)
            if ((context.longMatchColors[g]&(1u<<c)) && retained.largestGroups[c]>=context.goals.items[g].length)
                rowColors|=1u<<c;
    }
    AttackAlternative row;
    if (!rowColors || !AttackAlternativeGoals(context,{PHOrbGoalRow,rowColors,1,0},row) ||
        row.goals.count==PHOrbMaxGoals) return false;
    paired=row.goals;
    paired.items[paired.count++]={PHOrbGoalMatch,32,1,3};
    paired.firstWaveHearts=true;
    return PHOrbGoalsValid(&paired);
}

std::vector<AttackAlternative> AttackAlternatives(const PHOrbBoard &board, const Context &context,
    const Node &retained, const std::atomic_bool &cancel, Clock::time_point deadline, unsigned *evaluationCalls=nullptr) {
    std::vector<AttackAlternative> choices;
    const auto &roster=context.attack.roster;
    const auto interrupted=[&] { return cancel.load(std::memory_order_relaxed) || Clock::now()>=deadline; };
    const auto add=[&](PHOrbGoal goal, double benefit, bool masterRainbow=false, bool comboRefinement=false) {
        if (benefit<=0 || interrupted()) return;
        // A subset goal can still use its other colours. Removing forbidden
        // or unmatchable colours never reduces the required colour count.
        goal.colors &= uint8_t(~(context.fixedBoard.forbiddenMatchColors|context.unmatchable));
        if (goal.kind!=PHOrbGoalCombo && (!goal.colors ||
            (goal.kind==PHOrbGoalColors && Count(goal.colors)<goal.count))) return;
        AttackAlternative candidate;
        if (!AttackAlternativeGoals(context,goal,candidate,masterRainbow)) return;
        candidate.masterRainbow=masterRainbow;
        candidate.comboRefinement=comboRefinement;
        if (comboRefinement && context.activity.preferHeartRecovery) {
            const unsigned hearts=unsigned(std::count(board.types,board.types+board.width*board.height,5));
            Context paired=context; paired.goals=candidate.goals;
            AttackAlternative withHearts;
            // Improve Combo while retaining a useful heart distribution in
            // this optional target. Release still uses the original goals.
            if (AttackAlternativeGoals(paired,{PHOrbGoalMatch,32,uint8_t(hearts<6 ? 1 : hearts/3),
                uint8_t(hearts<6 ? hearts : 3)},withHearts)) {
                candidate.goals=withHearts.goals;
                candidate.goals.bonusFirstWave=paired.goals.bonusFirstWave;
                candidate.goals.firstWaveHearts=true;
            }
        } else if (comboRefinement && context.activity.preferHeartFour && retained.score.result.heartFours) {
            Context paired=context; paired.goals=candidate.goals;
            AttackAlternative withHeartFour;
            if (AttackAlternativeGoals(paired,{PHOrbGoalFour,32,1,0},withHeartFour)) {
                candidate.goals=withHeartFour.goals;
                candidate.goals.bonusFirstWave=paired.goals.bonusFirstWave;
                candidate.goals.firstWaveHearts=true;
            }
        }
        if (context.activity.preferFirstWaveCombos && !context.activity.preferLongMatchAttack &&
            !comboRefinement && retained.score.result.firstWaveCombos>candidate.goals.minimumFirstWaveCombos)
            candidate.goals.minimumFirstWaveCombos=uint8_t(retained.score.result.firstWaveCombos);
        if (context.activity.preferLongMatchAttack) for (unsigned g=0;g<context.goals.count;++g) {
            const auto &required=context.goals.items[g];
            if ((required.kind!=PHOrbGoalMatch && required.kind!=PHOrbGoalExact) || required.length<8 ||
                !(required.colors&goal.colors)) continue;
            bool longSupply=false;
            for (unsigned c=0;c<5;++c) if (required.colors&goal.colors&(1u<<c))
                longSupply|=unsigned(std::count(board.types,board.types+board.width*board.height,c))>=required.length;
            if (!longSupply) continue;
            candidate.longMatchShape |= goal.kind==PHOrbGoalRow ||
                (goal.kind==PHOrbGoalSquare && (required.kind==PHOrbGoalExact ? required.length==9 : required.length<=9)) ||
                (goal.kind==PHOrbGoalMatch && goal.length>=12 &&
                    (required.kind==PHOrbGoalMatch || required.length>=12));
        }
        if (masterRainbow) {
            const auto &t=context.attack.masterTiming;
            if (!t.known || !t.framesPerMove || !t.releaseFrames || t.limitFrames<=t.elapsedFrames+t.releaseFrames) return;
            candidate.stepLimit=std::min(unsigned(PHOrbMaxSteps),
                (unsigned(t.limitFrames)-t.elapsedFrames-t.releaseFrames)/t.framesPerMove);
            if (!candidate.stepLimit) return;
        }
        // No guidance graph needed for screening. All shared spinner phases
        // must have enough inventory; this still does not prove a layout exists.
        const auto probe=MakeDerivedContext(board,context,candidate.goals,false);
        if (interrupted()) return;
        if (InspectInventory(retained.cells,probe).issue.kind!=PHOrbInventoryKind::None) return;
        if (interrupted()) return;
        if (evaluationCalls) ++*evaluationCalls;
        if (Evaluate(retained.cells,probe).result.goalsMet && (!masterRainbow || unsigned(retained.length-1)<=candidate.stepLimit)) return;
        if (interrupted()) return;
        double proximity=0;
        const auto &patterns=probe.patterns[candidate.focus];
        for (const auto &pattern:patterns) {
            if (interrupted()) return;
            if (pattern.cells&context.dynamicSpinners) continue;
            for (unsigned c=0;c<5;++c) if (goal.colors&(1u<<c)) {
                unsigned filled=0;
                for (Bits rest=pattern.cells;rest;rest&=rest-1)
                    filled+=retained.cells[unsigned(__builtin_ctzll(rest))]==c;
                proximity=std::max(proximity,double(filled)/Count(pattern.cells));
            }
        }
        // Native per-member benefit, supply and current geometry choose the
        // directions. Original whole-board healing/output rank the results.
        candidate.priority=benefit*(1+proximity)/std::max(1u,Needed(goal,context.width,context.height));
        for (auto &existing:choices) {
            if (existing.masterRainbow!=candidate.masterRainbow || existing.focus!=candidate.focus ||
                !PHOrbSameSolveGoals(existing.goals,candidate.goals)) continue;
            existing.priority=std::max(existing.priority,candidate.priority);
            existing.longMatchShape|=candidate.longMatchShape;
            existing.comboRefinement|=candidate.comboRefinement; return;
        }
        choices.push_back(candidate);
    };
    // In 4P first-wave Combo priority, the ordinary beam can satisfy leader
    // clauses early while leaving first-wave Combo below inventory capacity.
    // Aim above the retained Combo even without a Combo awakening; canonical
    // release keeps every required clause and the original low-HP order.
    if (context.activity.preferFirstWaveCombos && !context.activity.preferLongMatchAttack && !board.spinnerMask) {
        Context ceiling=context;
        if (context.activity.preferHeartFour && retained.score.result.heartFours) {
            AttackAlternative withHeartFour;
            if (AttackAlternativeGoals(context,{PHOrbGoalFour,32,1,0},withHeartFour)) {
                withHeartFour.goals.firstWaveHearts=true;
                ceiling=MakeDerivedContext(board,context,withHeartFour.goals,false);
            }
        }
        const unsigned target=InspectInventory(retained.cells,ceiling).firstWaveComboUpper;
        if (target>retained.score.result.firstWaveCombos)
            add({PHOrbGoalCombo,0,uint8_t(target),0},1,false,true);
    }
    const auto totalATK=[](const PHOrbAttackMember &m) {
        double sum=0; for (double v:m.attribute) sum+=v; return sum;
    };
    for (unsigned c=0;c<5;++c) {
        const uint8_t mask=uint8_t(1u<<c);
        if (context.unmatchable&mask) continue;
        double shapes[PHOrbAttackShapes]{}, column=0, linked=0, row=0;
        for (const auto &m:roster.members) {
            const double factor[]{1,m.four,m.ell,m.tee,m.cross,m.square};
            for (unsigned s=1;s<PHOrbAttackShapes;++s)
                shapes[s]=std::min(1e60,shapes[s]+PHOrbAttackProduct(m.attribute[c],factor[s]-1));
            column=std::min(1e60,column+PHOrbAttackProduct(totalATK(m),m.column[c]-1));
            if (m.attribute[c]>0) linked=std::min(1e60,linked+PHOrbAttackProduct(totalATK(m),m.link12-1));
            row+=m.attribute[c]*roster.rowBonus[c];
        }
        const unsigned kinds[]{PHOrbGoalMatch,PHOrbGoalFour,PHOrbGoalL,PHOrbGoalT,PHOrbGoalCross,PHOrbGoalSquare};
        for (unsigned s=1;s<PHOrbAttackShapes;++s) add({uint8_t(kinds[s]),mask,1,0},shapes[s]);
        add({PHOrbGoalRow,mask,1,0},row);
        add({PHOrbGoalPureColumn,mask,1,0},column);
        add({PHOrbGoalMatch,mask,1,12},linked);
    }
    // Combo, rainbow and paired-colour awakenings also compete with shapes.
    // A temporary target does not assume a bonus Combo or a missing provider.
    const unsigned thresholds[]{7,10,14,15};
    for (unsigned threshold:thresholds) {
        const int needed=int(threshold)-context.attack.comboAdjustment;
        if (needed<1 || needed>14) continue;
        double benefit=0;
        for (const auto &m:roster.members) {
            const double factor=threshold==7 ? m.combo7 : threshold==10 ? m.combo10 :
                threshold==14 ? (m.combo7>0 ? m.combo14/m.combo7 : 1) : m.combo15;
            benefit=std::min(1e60,benefit+PHOrbAttackProduct(totalATK(m),factor-1));
        }
        add({PHOrbGoalCombo,0,uint8_t(needed),0},benefit/needed);
    }
    for (unsigned i=0;i<3;++i) {
        double rainbow=0,paired=0;
        for (const auto &m:roster.members) {
            rainbow=std::min(1e60,rainbow+PHOrbAttackProduct(totalATK(m),m.rainbow[i]-1));
            paired=std::min(1e60,paired+PHOrbAttackProduct(totalATK(m),m.paired[i]-1));
        }
        const uint8_t mask=uint8_t(i==0 ? 3u : i==1 ? 6u : 5u);
        if ((roster.colors&mask)==mask) add({PHOrbGoalColors,mask,2,0},paired/2);
        add({PHOrbGoalColors,roster.colors,uint8_t(i+3),0},rainbow/(i+3));
    }
    double masterBenefit=0;
    for (const auto &m:roster.members) if (m.masterRainbow) {
        double factor=1;
        for (unsigned n=0;n<m.masterRainbow;++n) factor=PHOrbAttackProduct(factor,50);
        masterBenefit=std::min(1e60,masterBenefit+PHOrbAttackProduct(totalATK(m),factor-1));
    }
    add({PHOrbGoalColors,roster.colors,4,0},masterBenefit/4,true);
    add({PHOrbGoalColors,roster.colors,5,0},masterBenefit/5,true);
    std::stable_sort(choices.begin(),choices.end(),[](const AttackAlternative &a,const AttackAlternative &b) {
        // Reserve both timed color directions when feasible. Their resulting
        // routes still compete on canonical output; neither becomes required.
        if (a.masterRainbow!=b.masterRainbow) return a.masterRainbow;
        // Large leader groups already spend the orbs. Reserve the bounded
        // directions for their effective rows/squares/links before unrelated
        // small shapes or another optional Combo threshold.
        if (a.longMatchShape!=b.longMatchShape) return a.longMatchShape;
        if (a.comboRefinement!=b.comboRefinement) return a.comboRefinement;
        return a.priority>b.priority;
    });
    if (choices.size()>4) choices.resize(4);
    return choices;
}
