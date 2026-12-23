// Sort compact indices, then copy only retained nodes. All scratch storage
// belongs to one solve and is reused across depths/passes, never across workers.
struct BeamSelectionScratch {
    static constexpr unsigned Buckets = std::max((1u << PHOrbMaxGoals) * PHOrbMaxGoals,
        (1u << PHOrbBasicTypes) * (PHOrbBasicTypes + 1u));
    std::vector<size_t> order, chosen, link;
    std::vector<uint8_t> selected;
    std::vector<unsigned> active;
    std::array<size_t,Buckets> head{}, tail{};
    VisitedSet layouts, alternatives;
    PHOrbBeamDiagnostics diagnostics{};
    explicit BeamSelectionScratch(size_t capacity) : layouts(std::min(size_t(512),capacity)), alternatives(128) {
        order.reserve(capacity); chosen.reserve(std::min(size_t(512),capacity)); link.reserve(capacity);
        selected.reserve(capacity); active.reserve(Buckets);
    }
};

void SelectBeam(std::vector<Node> &next, std::vector<Node> &beam, unsigned limit, unsigned depth,
    const Context &context, unsigned focus, bool thornComboPriority, BeamSelectionScratch &scratch,
    std::vector<Node> *discarded = nullptr, unsigned pass = 0) {
    const auto started = Clock::now();
    const size_t keep = std::min(size_t(limit),next.size()), none = next.size();
    auto &indices=scratch.order, &chosen=scratch.chosen;
    indices.resize(next.size()); std::iota(indices.begin(),indices.end(),size_t(0));
    chosen.clear(); scratch.selected.assign(next.size(),0);
    scratch.layouts.clear(); scratch.alternatives.clear();
    const auto order = [&](size_t a,size_t b) {
        return BetterForSearch(next[a],next[b],focus,thornComboPriority,context.allowPoisonWithHeartFour,context);
    };
    const bool comboSearch=context.activity.firstWaveOnly && context.activity.comboPriority;
    bool comboFrontier=comboSearch || context.goals.minimumFirstWaveCombos;
    if (!context.shapeGoals && !context.colorRecovery)
        for (unsigned g=0;g<context.goals.count;++g) comboFrontier|=context.goals.items[g].kind==PHOrbGoalCombo;
    const bool buckets=(context.shapeGoals || comboSearch || context.colorGuidance || context.comboDiversity) && keep>=4 && keep<next.size();
    const size_t elite=buckets ? keep-keep/4 : keep;
    if (buckets) std::sort(indices.begin(),indices.end(),order);
    else std::partial_sort(indices.begin(),indices.begin()+keep,indices.end(),order);
    auto take=[&](size_t rank) {
        chosen.push_back(rank); scratch.selected[rank]=1;
    };
    for (size_t rank=0;rank<elite;++rank) {
        take(rank);
        if (buckets) scratch.layouts.insert(LayoutKey(next[indices[rank]],context));
    }
    unsigned repairs=0, repairGoals=0, repairRank=0;
    if (buckets) {
        scratch.head.fill(none); scratch.tail.fill(none);
        scratch.link.assign(next.size(),none); scratch.active.clear();
        for (size_t rank=elite;rank<next.size();++rank) {
            const auto &node=next[indices[rank]];
            const auto &score=node.score;
            const unsigned startRegion=(node.path[0] % context.width) * 2 / context.width +
                2 * ((node.path[0] / context.width) * 2 / context.height);
            const unsigned bucket=context.comboDiversity ? startRegion * PHOrbMaxCells + node.path[node.length-1] :
                context.thornStartDiversity ? node.path[0] * (PHOrbBasicTypes + 1u) + score.weakestColor :
                context.colorGuidance ? score.missingColors | (unsigned(score.weakestColor)<<PHOrbBasicTypes) :
                score.missing | (unsigned(score.focus)<<PHOrbMaxGoals);
            if (scratch.head[bucket]==none) { scratch.head[bucket]=rank; scratch.active.push_back(bucket); }
            else scratch.link[scratch.tail[bucket]]=rank;
            scratch.tail[bucket]=rank;
        }
        auto fillBuckets=[&](size_t target) {
            bool added=true;
            while (chosen.size()<target && added) {
                added=false;
                for (size_t k=0;k<scratch.active.size() && chosen.size()<target;++k) {
                    auto &cursor=scratch.head[scratch.active[(k+depth)%scratch.active.size()]];
                    while (cursor!=none) {
                        const size_t rank=cursor; cursor=scratch.link[rank];
                        if (!scratch.selected[rank] && scratch.layouts.insert(LayoutKey(next[indices[rank]],context))) {
                            take(rank); added=true; break;
                        }
                    }
                }
            }
        };
        // Preserve the primary beam's policy. Only existing ordinary recovery
        // passes reserve up to half the diversity quota (at most six slots) for
        // a strictly better individual missing-goal hint. No added pass/time.
        const auto &leader=next[indices[0]].score.result;
        const size_t repairCap=context.repairDiversity && !leader.goalsMet ?
            std::min(size_t(context.goals.count),(keep-elite)/2) : 0;
        fillBuckets(keep-repairCap);
        for (unsigned lane=0;lane<context.goals.count && repairs<repairCap;++lane) {
            const unsigned goal=(lane+depth)%context.goals.count;
            if (leader.goalHits[goal]>=context.goals.items[goal].count) continue;
            unsigned progress=0;
            for (size_t rank:chosen) progress=std::max(progress,next[indices[rank]].score.goalProgress[goal]);
            size_t winner=none;
            for (size_t rank=elite;rank<next.size();++rank) {
                const auto &node=next[indices[rank]]; const auto &value=node.score.result;
                if (scratch.selected[rank] || node.score.goalProgress[goal]<=progress ||
                    value.hazardsSafe!=leader.hazardsSafe || value.unmatchedBombs!=leader.unmatchedBombs ||
                    value.poisonErased!=leader.poisonErased || value.mortalPoisonErased!=leader.mortalPoisonErased ||
                    scratch.layouts.contains(LayoutKey(node,context))) continue;
                winner=rank; progress=node.score.goalProgress[goal];
            }
            if (winner!=none) {
                take(winner); scratch.layouts.insert(LayoutKey(next[indices[winner]],context));
                ++repairs; repairGoals|=1u<<goal; repairRank=std::max(repairRank,unsigned(winner+1));
            }
        }
        fillBuckets(keep);
        for (size_t rank=elite;rank<next.size() && chosen.size()<keep;++rank)
            if (!scratch.selected[rank]) take(rank);
    }
    const size_t beforeDiscarded=discarded ? discarded->size() : 0;
    if (discarded) {
        if (!buckets) std::sort(indices.begin()+keep,indices.end(),order);
        const size_t cap=std::min(size_t(128),keep);
        for (size_t rank=0;rank<indices.size() && discarded->size()<cap;++rank) {
            if (scratch.selected[rank]) continue;
            const auto &node=next[indices[rank]];
            // Combo clauses have no target shape. Their empty layout hints
            // would merge unrelated boards sharing a start/end region.
            if (scratch.alternatives.insert(comboFrontier ? Hash(node,context.width*context.height) : LayoutKey(node,context)))
                discarded->push_back(node);
        }
    }
    // Interleave indices before the only retained-node copy. This keeps the
    // old 3:1 exploration order when a deadline cuts the next layer short.
    beam.clear();
    size_t normal=0, diverse=elite;
    while (normal<elite || diverse<chosen.size()) {
        for (unsigned k=0;k<3 && normal<elite;++k) beam.push_back(next[indices[chosen[normal++]]]);
        if (diverse<chosen.size()) beam.push_back(next[indices[chosen[diverse++]]]);
    }
    auto &d=scratch.diagnostics;
    d.samples[d.rounds%PHOrbBeamSampleLimit]={uint16_t(next.size()),uint16_t(keep),uint16_t(elite),
        uint16_t(repairRank),uint8_t(pass),uint8_t(depth+1),uint8_t(repairs),uint8_t(repairGoals)};
    ++d.rounds; d.candidates+=uint32_t(next.size()); d.kept+=uint32_t(keep); d.repairKept+=repairs;
    d.nodeCopies+=uint32_t(keep+(discarded ? discarded->size()-beforeDiscarded : 0));
    d.selectionMicros+=uint64_t(std::chrono::duration_cast<std::chrono::microseconds>(Clock::now()-started).count());
}
