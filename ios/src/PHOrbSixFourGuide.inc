#include "PHOrbSixFourTransport.inc"
// Search-only guidance for six first-removal fours. A swap changes at most
// two colour masks, so cache each colour's template work independently. This
// is never a release evaluator: every proposed winner goes through Evaluate
// with all original shared phases, and then the ordinary route replay.
struct SixFourGuideNode {
    Cells cells{};
    Cells thorns{};
    std::array<Bits,PHOrbBasicTypes> colors{};
    std::array<uint16_t,PHOrbBasicTypes> values{}, layouts{};
    std::array<uint8_t,PHOrbMaxSteps+1> path{};
    unsigned score = 0;
    uint32_t thornDamage=0;
    uint8_t thornContacts=0;
    uint64_t key = 0;
    uint8_t length = 1, mask = 0;
};

// Sort compact ranks instead of repeatedly moving the board, thorns and
// path. Reuse storage across depths/passes; only retained nodes are copied.
// Candidate keys are unique within a depth (the caller's VisitedSet).
class SixFourGuideSelection {
    struct Rank { uint64_t key; unsigned score; size_t index; };
    std::vector<Rank> _ranked;
    std::vector<uint8_t> _selected;
    VisitedSet _layouts;
public:
    explicit SixFourGuideSelection(size_t expected) : _layouts(expected) {
        _ranked.reserve(expected); _selected.reserve(expected);
    }
    void select(const std::vector<SixFourGuideNode> &next, std::vector<SixFourGuideNode> &beam,
        unsigned limit, unsigned depth, unsigned width, bool spreadEndpoints) {
        _ranked.clear();
        for (size_t i=0;i<next.size();++i) _ranked.push_back({next[i].key,next[i].score,i});
        std::sort(_ranked.begin(),_ranked.end(),[](const Rank &a,const Rank &b) {
            return a.score!=b.score ? a.score>b.score : a.key<b.key;
        });
        const size_t keep=std::min(next.size(),size_t(limit));
        beam.clear(); _layouts.clear(); _selected.assign(next.size(),0);
        std::array<unsigned,PHOrbMaxCells> endpoints{};
        for (size_t i=0;i<_ranked.size() && beam.size()<keep;++i) {
            const auto &node=next[_ranked[i].index];
            if (spreadEndpoints) {
                if (endpoints[node.path[depth+1]]++<std::max(1u,limit/32)) {
                    beam.push_back(node); _selected[i]=1;
                }
                continue;
            }
            uint64_t key=node.path[0];
            for (auto tag:node.layouts) { key^=tag; key*=UINT64_C(1099511628211); }
            key^=node.path[depth+1]/width;
            const bool distinct=_layouts.insert(key);
            if (beam.size()<keep/2 || distinct) { beam.push_back(node); _selected[i]=1; }
        }
        for (size_t i=0;i<_ranked.size() && beam.size()<keep;++i)
            if (!_selected[i]) beam.push_back(next[_ranked[i].index]);
    }
};

class SixFourGuide {
    struct Entry { Bits key = UINT64_MAX; uint16_t value = 0, layout = 0; bool hit = false; };
    const Context &_context;
    const std::vector<Pattern> &_patterns;
    std::array<Bits,PHOrbBasicTypes> _possible{};
    std::vector<Entry> _cache;
    bool _detailedKey;
    unsigned _distanceWeight = 40, _holeWeight = 150, _borderWeight = 150, _hitBonus = 500, _focus = PHOrbBasicTypes;
public:
    explicit SixFourGuide(const Context &context, bool detailedKey=false) : _context(context), _patterns(context.patterns[0]),
        _cache(PHOrbBasicTypes * 4096), _detailedKey(detailedKey) {
        for (unsigned phase=0;phase<context.variants;++phase)
            for (Bits rest=context.dynamicSpinners;rest;rest&=rest-1) {
                const unsigned cell=unsigned(__builtin_ctzll(rest));
                _possible[context.spinnerStates[phase][cell]] |= Bits(1)<<cell;
            }
    }
    void pass(unsigned index, const std::array<unsigned,PHOrbBasicTypes> *focusOrder=nullptr) {
        const unsigned round=index/2;
        _holeWeight=index&1 ? 0 : 150;
        _distanceWeight=index&1 ? 8 : 40;
        _hitBonus=index&1 ? 0 : 500;
        _borderWeight=round>6 ? 100+50*(round%3) : 150;
        _focus=round ? (round-1)%PHOrbBasicTypes : unsigned(PHOrbBasicTypes);
        if (focusOrder && round) _focus=(*focusOrder)[_focus];
        for (auto &entry:_cache) entry.key=UINT64_MAX;
    }
    void color(SixFourGuideNode &node, unsigned color) {
        const Bits orbs=node.colors[color];
        auto &entry=_cache[color*4096 + size_t(((orbs^(orbs>>19))*UINT64_C(0x9e3779b97f4a7c15))>>52)];
        if (entry.key!=orbs) {
            unsigned best=0, layout=0; bool hit=false;
            for (unsigned p=0;p<_patterns.size();++p) {
                const auto &pattern=_patterns[p];
                // Stable templates guide exploration. Different per-phase
                // alternatives remain possible in the general fallback.
                if (pattern.cells&_context.dynamicSpinners) continue;
                Bits holes=pattern.cells&~orbs;
                if (holes&_context.blocked) continue;
                const unsigned missing=Count(holes);
                if (!missing && !(MarkedRuns(orbs|_possible[color],_context)&pattern.border)) {
                    hit=true; best=1000; layout=p; break;
                }
                constexpr unsigned filledScore[5]={950,700,420,160,0};
                unsigned value=_holeWeight ? 950-_holeWeight*missing : filledScore[missing];
                if (value<=best) continue;
                unsigned cost=_borderWeight*Count(MarkedRuns(orbs|pattern.cells|_possible[color],_context)&pattern.border);
                Bits supply=orbs&~pattern.cells&~_context.blocked;
                if (Count(supply)<missing) continue;
                bool reachable=true;
                while (holes && cost<value-best) {
                    unsigned cell=unsigned(__builtin_ctzll(holes));
                    if (_holeWeight) {
                        // Assign different donors, hardest hole first. This
                        // is a heuristic, not a feasibility or route bound.
                        unsigned farthest=0;
                        for (Bits todo=holes;todo;todo&=todo-1) {
                            const unsigned target=unsigned(__builtin_ctzll(todo));
                            unsigned distance=1;
                            while (distance<=_context.distanceDepth[target] &&
                                !(supply&_context.distanceMasks[target][distance])) ++distance;
                            if (distance>farthest) { farthest=distance; cell=target; }
                        }
                    }
                    holes&=~(Bits(1)<<cell);
                    unsigned distance=1;
                    while (distance<=_context.distanceDepth[cell] &&
                        !(supply&_context.distanceMasks[cell][distance])) ++distance;
                    if (distance>_context.distanceDepth[cell]) { reachable=false; break; }
                    cost+=_distanceWeight*(distance-1);
                    if (_holeWeight) {
                        const Bits nearest=supply&_context.distanceMasks[cell][distance];
                        supply&=~(nearest&(~nearest+1));
                    }
                }
                if (!reachable) continue;
                value-=std::min(value,cost);
                if (value>best) { best=value; layout=p; }
            }
            entry={orbs,uint16_t(best),uint16_t(layout),hit};
        }
        node.values[color]=entry.value; node.layouts[color]=entry.layout;
        node.mask=uint8_t((node.mask&~(1u<<color)) | (entry.hit ? 1u<<color : 0));
    }
    void total(SixFourGuideNode &node) const {
        node.score=0; node.key=UINT64_C(14695981039346656037);
        for (unsigned c=0;c<PHOrbBasicTypes;++c) {
            node.score+=node.values[c]*(c==_focus ? 2u : 1u);
            node.key^=node.colors[c]; node.key*=UINT64_C(1099511628211);
        }
        node.key^=node.path[node.length-1]; node.key*=UINT64_C(1099511628211);
        if (_detailedKey) for (unsigned i=0;i<_context.width*_context.height;++i) {
            node.key^=uint64_t(node.thorns[i]) | (uint64_t(node.cells[i])<<8);
            node.key*=UINT64_C(1099511628211);
        }
        if (_detailedKey) { node.key^=node.thornDamage; node.key*=UINT64_C(1099511628211); }
        node.score+=_hitBonus*Count(node.mask);
    }
};

// Ordinary six singleton fours, including poison and displaced thorn tokens.
// Segment repair/transport keep their original hazard-free eligibility.
bool SixFourPanelGuideEligible(const PHOrbBoard &board, const PHOrbSolveOptions &o) {
    if (o.fixedBoard.mode!=PHOrbFixedBoardMode::Normal || o.fixedBoard.unmatchableRecoveryColors ||
        !o.recoveryPasses || o.fishCell>=0 || o.activity.firstWaveOnly || o.activity.preparation || o.activity.colors ||
        board.unmatchableColors || (board.spinnerColors&~63u) || (board.minErase && board.minErase!=3) ||
        board.minMatch>3 || o.goals.count!=6) return false;
    unsigned colors=0;
    for (const auto &g:o.goals.items) {
        if (g.kind!=PHOrbGoalFour || g.count!=1 || g.length || !g.colors || g.colors>32 ||
            (g.colors&(g.colors-1)) || (colors&g.colors)) return false;
        colors|=g.colors;
    }
    for (unsigned i=0;i<unsigned(board.width)*board.height;++i)
        if (board.flags[i]&(PHOrbFlagNail|PHOrbFlagCombo)) return false;
    return colors==63;
}

template <typename RecordSolution>
bool SearchSixFourGuide(const PHOrbBoard &board, const PHOrbSolveOptions &options, const Context &context,
    const std::atomic_bool &cancel, Clock::time_point start, Clock::time_point deadline, Node &best, bool &found,
    unsigned &evaluated, unsigned &exploredDepth, unsigned &passes, unsigned &guidePasses,
    unsigned &guideCandidates, EvaluationCache &cache, const RecordSolution &recordSolution, bool panel=false) {
    SixFourGuide guide(context,panel);
    const unsigned size=context.width*context.height;
    const auto interrupted=[&]() { return cancel.load(std::memory_order_relaxed) || Clock::now()>=deadline; };
    std::vector<SixFourGuideNode> beam, next;
    beam.reserve(std::max(size,options.beam)); next.reserve(options.beam*(options.diagonal ? 8u:4u));
    VisitedSet visited(options.beam*(options.diagonal ? 8u:4u));
    SixFourGuideSelection selection(options.beam*(options.diagonal ? 8u:4u));
    std::array<unsigned,PHOrbBasicTypes> inventory{};
    for (unsigned i=0;i<size;++i) if (board.types[i]<PHOrbBasicTypes && !(context.dynamicSpinners&(Bits(1)<<i))) ++inventory[board.types[i]];
    unsigned rare=0;
    for (unsigned c=1;c<PHOrbBasicTypes;++c) if (inventory[c]<inventory[rare]) rare=c;
    // When holding a different colour, transport already ranks the scarce
    // four by its exact distance. Focus the other colours by available supply.
    std::array<unsigned,PHOrbBasicTypes> otherFocus{0,1,2,3,4,5};
    std::stable_sort(otherFocus.begin(),otherFocus.end(),[&](unsigned a,unsigned b) {
        if (a==rare || b==rare) return a!=rare && b==rare;
        return inventory[a]<inventory[b];
    });
    bool transportEligible=!panel && !options.diagonal && inventory[rare]==4;
    const auto &t=options.thorns;
    const bool budgetKnown=t.known && t.hp && t.hp<=t.maximumHP && t.maximumHP<=INT32_MAX && t.pendingDamage<t.hp;
    const uint32_t thornBudget=budgetKnown ? t.hp-t.pendingDamage-1 : 0;
    // A stationary orb on tape/locked spinner needs a different target set.
    // Preserve the ordinary template passes for those boards.
    for (unsigned i=0;i<size;++i)
        if (board.types[i]==rare && (context.blocked&(Bits(1)<<i)) &&
            !(context.dynamicSpinners&(Bits(1)<<i))) transportEligible=false;
    // The distance table is part of this same search budget. Scarce
    // orthogonal supply and diagonal boards need their complete focus cycle:
    // stopping it at 2/3 can discard a route that fits the original deadline
    // (the recorded B5 diagonal board reaches its winner in a later pass).
    // Other boards retain their reservation. Completed unsuccessful passes
    // still leave any unused time to the general search and repair.
    if (panel) deadline=start+(deadline-start)/2;
    else if (!transportEligible && !options.diagonal) deadline=start+(deadline-start)*2/3;
    SixFourTransport transport(context,rare);
    for (unsigned pass=0;pass<48 && !interrupted();++pass) {
        // Keep the first ordinary opportunities and the full diagonal policy.
        // Orthogonal four-orb supply tries a complete colour-focus cycle in
        // the small held-colour table before building the larger other-colour
        // table. Later passes alternate the two lanes. Other inventories get
        // two rare-colour passes before resuming
        // ordinary guidance. All setup and exploration share this deadline.
        const bool transportPass=transportEligible && pass>=2;
        const bool rarePass=panel ? pass==0 || pass==1 : !options.diagonal && inventory[rare]>4 && (pass==2 || pass==3);
        constexpr unsigned cycle=2*(PHOrbBasicTypes+1);
        const unsigned transportPassIndex=pass>=2 ? pass-2 : 0;
        const unsigned hintPass=transportPass ? transportPassIndex<2*cycle ? transportPassIndex%cycle :
            cycle+(transportPassIndex-2*cycle)/2 : rarePass ? (panel ? pass : pass-2) :
            !options.diagonal && inventory[rare]>4 && pass>=4 ? pass-2 : pass;
        const bool held=transportPass && (transportPassIndex<cycle ||
            (transportPassIndex>=2*cycle && !(transportPassIndex&1)));
        if (transportPass && !transport.build(held,cancel,deadline)) break;
        ++passes; ++guidePasses; guide.pass(hintPass,transportPass && !held ? &otherFocus : nullptr);
        SixFourGuideNode initial;
        std::copy_n(board.types,size,initial.cells.begin());
        for (unsigned i=0;i<size;++i) {
            if (initial.cells[i]<PHOrbBasicTypes && !(context.dynamicSpinners&(Bits(1)<<i)))
                initial.colors[initial.cells[i]]|=Bits(1)<<i;
            initial.thorns[i]=board.flags[i]&PHOrbFlagThorn ? board.thornDamage[i] : 0;
        }
        for (unsigned c=0;c<PHOrbBasicTypes;++c) guide.color(initial,c);
        beam.clear();
        for (unsigned i=0;i<size;++i) if (PHOrbCanStartAt(&board,i) &&
            (!transportPass || (board.types[i]==rare)==held)) {
            auto node=initial; node.path[0]=uint8_t(i); guide.total(node); beam.push_back(node);
        }
        SixFourGuideNode partial=initial;
        for (unsigned depth=0;depth<options.steps && !interrupted();++depth) {
            next.clear(); visited.clear();
            for (const auto &parent:beam) {
                if (interrupted()) break;
                const unsigned current=parent.path[depth];
                Bits neighbors=MoveNeighbours(Bits(1)<<current,context)&~context.blocked;
                if (depth) neighbors&=~(Bits(1)<<parent.path[depth-1]);
                while (neighbors) {
                    const unsigned cell=unsigned(__builtin_ctzll(neighbors)); neighbors&=neighbors-1;
                    auto child=parent; child.path[child.length++]=uint8_t(cell);
                    if (child.thorns[cell]) {
                        const uint32_t damage=PHOrbThornDamage(child.thorns[cell],t.maximumHP);
                        if (!budgetKnown || uint64_t(child.thornDamage)+damage>thornBudget) continue;
                        child.thornDamage+=damage; ++child.thornContacts;
                    }
                    const unsigned a=child.cells[current], b=child.cells[cell];
                    std::swap(child.cells[current],child.cells[cell]);
                    std::swap(child.thorns[current],child.thorns[cell]);
                    if (a!=b) {
                        const Bits moved=(Bits(1)<<current)|(Bits(1)<<cell);
                        if (a<PHOrbBasicTypes) { child.colors[a]^=moved; guide.color(child,a); }
                        if (b<PHOrbBasicTypes) { child.colors[b]^=moved; guide.color(child,b); }
                    }
                    guide.total(child); ++evaluated; ++guideCandidates;
                    exploredDepth=std::max(exploredDepth,depth+1);
                    if (!visited.insert(child.key)) continue;
                    if (child.score>partial.score) partial=child;
                    if (child.mask==63) {
                        Node candidate; candidate.cells=child.cells; candidate.path=child.path; candidate.length=child.length;
                        candidate.thorns=child.thorns; candidate.thornDamage=child.thornDamage; candidate.thornContacts=child.thornContacts;
                        candidate.score=Evaluate(candidate.cells,context); ++cache.calls;
                        if (candidate.thornContacts && !PHOrbThornRecoverySatisfied(candidate.score.result,options))
                            candidate.score.result.hazardsSafe=false;
                        if (candidate.score.result.goalsMet && candidate.score.result.hazardsSafe) {
                            if (!found || Better(candidate,best,options.thornComboPriority,context.allowPoisonWithHeartFour,
                                context.activity,true,context.fixedBoard,context.attack.masterTiming)) {
                                best=candidate; found=true;
                                recordSolution();
                            }
                            if (!context.healing.target && !candidate.score.result.attackPreference &&
                                !context.attack.minimal) return true;
                        }
                    }
                    if (transportPass) {
                        const unsigned cost=transport.cost(child.colors[rare],cell,held);
                        if (cost>options.steps-depth-1) continue;
                        const unsigned penalty=cost*(held ? 60u : 20u)+(held ? 0u : child.values[rare]);
                        child.score-=std::min(child.score,penalty);
                    } else if (rarePass) child.score+=4*child.values[rare];
                    next.push_back(child);
                }
            }
            if (interrupted() || next.empty()) break;
            selection.select(next,beam,options.beam,depth,context.width,transportPass || rarePass);
        }
        if (partial.length>1 && !interrupted()) {
            Node candidate; candidate.cells=partial.cells; candidate.path=partial.path; candidate.length=partial.length;
            candidate.thorns=partial.thorns; candidate.thornDamage=partial.thornDamage; candidate.thornContacts=partial.thornContacts;
            candidate.score=Evaluate(candidate.cells,context); ++cache.calls;
            if (candidate.thornContacts && !PHOrbThornRecoverySatisfied(candidate.score.result,options))
                candidate.score.result.hazardsSafe=false;
            if (!found || Better(candidate,best,options.thornComboPriority,context.allowPoisonWithHeartFour,context.activity,true,context.fixedBoard,context.attack.masterTiming)) {
                best=candidate; found=true;
                recordSolution();
            }
        }
    }
    return false;
}
