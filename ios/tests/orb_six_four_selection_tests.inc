// Explicit retained-order fixtures exercise diversity and refill separately
// from scoring. Whole recorded solves also compare against the prior source.
static void SixFourSelectionTests() {
    std::vector<SixFourGuideNode> candidates;
    for (unsigned i=0;i<12;++i) {
        SixFourGuideNode node;
        node.key=1000+i; node.score=100-i/3;
        node.cells.fill(uint8_t(i)); node.thorns.fill(uint8_t(i+1));
        node.colors.fill(i*17); node.values.fill(uint16_t(i*3));
        node.layouts.fill(uint16_t(i/3));
        node.path.fill(uint8_t(i)); node.path[0]=0; node.path[2]=uint8_t(7+i/3);
        node.length=3; node.mask=uint8_t(i); node.thornDamage=i*9; node.thornContacts=uint8_t(i);
        candidates.push_back(node);
    }
    const auto original=candidates;
    const auto same=[](const SixFourGuideNode &a,const SixFourGuideNode &b) {
        return a.key==b.key && a.score==b.score && a.cells==b.cells && a.thorns==b.thorns &&
            a.colors==b.colors && a.values==b.values && a.layouts==b.layouts && a.path==b.path &&
            a.length==b.length && a.mask==b.mask && a.thornDamage==b.thornDamage && a.thornContacts==b.thornContacts;
    };
    SixFourGuideSelection selection(1);
    std::vector<SixFourGuideNode> beam;
    // First half admits repeated layouts, later distinct layouts precede the
    // refill. Endpoint passes instead admit one candidate per endpoint.
    const unsigned ordinary[]={0,1,2,3,6,9,4,5}, endpoints[]={0,3,6,9,1,2,4,5};
    for (unsigned trial=0;trial<4;++trial) {
        const bool spread=trial&1;
        selection.select(candidates,beam,8,1,7,spread);
        Check(beam.size()==8,"six-four selection retains the requested beam width");
        for (unsigned i=0;i<beam.size();++i)
            Check(same(beam[i],original[(spread ? endpoints : ordinary)[i]]),
                "six-four diversity/refill preserves exact order and complete candidate payload");
        for (const auto &node:candidates)
            Check(same(node,original[node.key-1000]),"six-four ranking leaves source candidates intact");
        std::reverse(candidates.begin(),candidates.end());
    }
    candidates.resize(3);
    selection.select(candidates,beam,64,1,7,false);
    Check(beam.size()==3 && same(beam[0],original[0]) && same(beam[2],original[2]),
        "reused six-four storage handles a smaller frontier and a larger beam");
    selection.select(candidates,beam,0,1,7,true);
    Check(beam.empty(),"zero beam capacity retains no stale candidate");
    candidates.clear();
    selection.select(candidates,beam,64,1,7,false);
    Check(beam.empty(),"empty frontier clears a reused beam");
    for (unsigned i=0;i<4096;++i) {
        auto node=original[0]; node.key=i; node.score=i;
        candidates.push_back(node);
    }
    for (bool spread : {false,true}) {
        selection.select(candidates,beam,512,1,7,spread);
        Check(beam.size()==512,"large duplicate-layout frontier fills its beam");
        for (unsigned i=0;i<beam.size();++i)
            Check(beam[i].key==4095-i,"six-four scratch growth preserves ranked refill without stale selections");
    }
}
