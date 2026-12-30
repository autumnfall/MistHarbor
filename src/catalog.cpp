#include "harbor.hpp"
namespace mh {
const Challenge challenges[TrialCount]={
    {"双蟹","两铁甲蟹各 +5 攻，本笔各供 4 甲","悬赏状","每海首次胜强敌，各得 2 / 2 / 3 金"},
    {"逆风","起手颜色与上笔相同，来袭 +6","蓄电池","每场战斗开局多带 1 法力"},
    {"缺粮","修理每格 1 点，战后不送 2 修复","备件箱","每战首次受损时连修，额外修 4"}
};
const char* const provisions[4]={"未带补给","预支薪金","蓄能瓶","应急浮舱"};
// Each of these actions also earns a mark after the encounter. None of
// the effects changes its own condition or any other study requirement.
const Subject syllabus[Studies]={
    {"远射","一段连满 5 炮","追加 4 伤，穿甲 4",2,22},
    {"索降","破蟹后续连非炮弹","本笔获得 4 盾",2,22},
    {"双响","连炮并施法","施法后返 3 法力",3,32},
    {"棘盾","连盾且格挡满 8","追加 6 反击",2,22},
    {"冲角","同笔连盾和炮","追加 7 伤",2,22},
    {"救生艇","船体受损时连修理","本笔获得 4 盾",3,32},
    {"黑旗","同笔连金币和炮","追加 4 伤，穿甲 3",2,22},
    {"金帆","一笔连满 4 金币","本笔获得 4 盾",2,22},
    {"佯攻","施放低档技能","夺攻上限增加 3",3,32}
};
const char* const spellTiers[4]={"充能","低档","中档","高档"};
const ActiveSpell abilities[3*SpellForms]={
    {"舷侧齐射","高伤穿甲，可直接击沉",
     {"追加 6 伤","追加 14 伤，穿甲 4","追加 24 伤，穿甲 10"},
     {0,6,14,24},{},{0,0,4,10}},
    {"压制齐射","本笔连满 4 炮，削弱敌人本体",
     {"追加 4 伤，四炮减 3 攻","9 伤穿 2，四炮减 5 攻","16 伤穿 4，四炮减 7 攻"},
     {0,4,9,16},{0,3,5,7},{0,0,2,4}},
    {"引火连射","击破甲板蟹并续连，返还法力",
     {"追加 5 伤，续连返 1 蓝","12 伤穿 3，续连返 1 蓝","22 伤穿 6，续连返 2 蓝"},
     {0,5,12,22},{0,1,1,2},{0,0,3,6}},
    {"紧急布防","立即加盾，高档最多留 6 盾",
     {"获得 5 盾","获得 9 盾，挡满 8 反击 2","得 12 盾，挡满 8 反击 4，留盾 6"},
     {0,5,9,12},{0,0,2,4},{}},
    {"震甲反击","本笔实际格挡满 8，重击敌人",
     {"得 3 盾，挡满 8 反击 6","得 6 盾，挡满 8 反击 11","得 9 盾，挡满 8 反击 16"},
     {0,3,6,9},{0,6,11,16},{}},
    {"轮班布防","护盾分两笔到达，次笔盾不再留存",
     {"得 2 盾，下笔再得 4 盾","得 5 盾，下笔再得 7 盾","得 8 盾，下笔再得 10 盾"},
     {0,2,5,8},{0,4,7,10},{}},
    {"夺炮令","夺敌人本体攻击，转为等量伤害",
     {"夺取至多 4 攻转为伤害","夺 8 攻，下笔首段炮 +4 伤","夺 11 攻，追加 10 伤"},
     {0,4,8,11},{0,0,4,10},{}},
    {"夹击令","本笔连满 3 金币，夺攻伤害翻倍",
     {"夺 3 攻，三金币伤害翻倍","夺 7 攻，三金币伤害翻倍","夺 13 攻，三金币伤害翻倍"},
     {0,3,7,13},{},{}},
    {"回流令","出手前持有 18 金，施法返蓝",
     {"夺 3 攻，持 18 金返 1 蓝","夺 6 攻，持 18 金返 2 蓝","夺 9 攻，持 18 金返 3 蓝"},
     {0,3,6,9},{0,1,2,3},{}}
};
const char* Report::label(int src,int who,int form) const {
    if(src<ItemCount)return perks[src].name;
    const char* const text[]={
        "基础炮弹","基础盾牌","基础修理","基础金币",captains[who].trait,"破蟹续连","每段强化","战前补给","击破甲板蟹","海兽护甲",
        "海兽攻击","存活甲板蟹","卸甲","打断重压","重钳反弹","护盾格挡","超出船体上限","上回合留盾",
        "被掠夺","夺回金币","金币上限","加固船体","金币诱饵","化解猛咬","格挡满八","三炮避刺","变招闪拳","续连破雾","破蟹驱雾","四连凿壳","截断蓄电","拦截俯冲","增援护甲",
        ability(who,form).name,"抵消护甲","夺炮追击","回蓝上限","法力溢出","应急浮舱","船长战术","打断涌潮","变招避风","备件箱","出手时蟹甲","化解落锚","击退夜袭","灯塔战旗","首胜战备","轮班来盾","技能返蓝"
    };
    static_assert(sizeof text/sizeof text[0]==Sources-ItemCount,"Missing combat source label");
    return text[src-ItemCount];
}
const char* const tides[TideCount]={"平潮","涨潮","黑潮"};
const char* const names[5]={"炮弹","护盾","金币","修理","甲板蟹"};
const char* const locations[NodeCount]={"狩猎","沉船","风暴","商船","船坞","强敌","决战","守关首领","护航","信号塔"};
const char* const waters[Stops]={
    "白帆湾","鲸骨滩","珊瑚门","白沙港","浅潮礁","逆风岬","孤帆屿","鸥鸣岸","静水湾","龟背礁",
    "沉钟峡","碎钟岸","漩涡口","雾中港","铁锚湾","逆流暗礁","断桅滩","暗流湾","深蓝礁","巨钳海沟",
    "破浪口","夜雾浅滩","沉星海","月影港","黑帆屿","雷鸣峡","暗潮沟","残灯岸","望夜台","永夜之眼"
};
const char* const oldWaters[OldStops]={"白帆湾","鲸骨滩","龟背礁","沉钟峡","逆流暗礁","巨钳海沟","破浪口","夜雾浅滩","永夜之眼"};
const char* const regions[3]={"白帆湾","沉钟峡","永夜之眼"};
const char* const ports[2]={"避风锚地","最后灯塔"};
const Bio captains[3]={
    {"炮手","穿甲齐射","单段四炮 +2 伤，半血及以下每笔另 +4 盾","破蟹续炮，单发基础伤害翻倍"},
    {"铁卫","坚壁反击","连盾每挡 2 点反击 1，挡满 8 再反击 2","破蟹续盾，每挡 1 点反击 1，满 8 仍加 2"},
    {"私掠者","满舱而归","每 2 枚金加 1 伤 1 盾，向上取整，限 3 盾","破蟹续金，本笔额外获得 2 点护盾"}
};
// Description lines also appear in the compact 3DS touch panel.
const Perk perks[ItemCount]={
    {"火药师","单段连够 4 枚炮弹","额外造成 3 点伤害",Shot,0},
    {"钩索手","每击破一只甲板蟹","对海兽追加 4 点伤害",Shot,0},
    {"账房","开战获得 1 点法力","持有 10 金时改为 2 点",Coin,0},
    {"木匠","每连出一段修理","同时获得 4 点护盾",Fix,0},
    {"帆匠","每连出一段护盾","额外格挡 3 点伤害",Ward,0},
    {"连弩手","一次连线达到 5 格","对海兽追加 3 点伤害",Shot,0},
    {"副炮手","每笔首次破蟹续炮多 1 发","计入本段炮伤和炮数门槛",Shot,0},
    {"船医","每击破一只甲板蟹","恢复 3 点船体",Fix,0},
    {"瞭望手","每战前两回合","每段炮弹额外造成 4 伤",Shot,0},
    {"跳帮手","每战一次，连金后点蟹击破","普通 3 金铁甲 4 金，少回蓝",Coin,0},
    {"寻宝客","每胜多得 3 金，每海一次","商船或港口换一件联动商品",Coin,0},
    {"采珠人","每战两次，连三盾挡满 8","回合末回 1 蓝，全挡回 2 蓝",Ward,0},
    {"铸甲师","每 1 点溢出的修理","转为当回合 1 点护盾",Fix,1},
    {"掌舵手","一笔击破甲板蟹并续连","额外获得 4 点护盾",Ward,1},
    {"炊事长","每场胜利后","额外恢复 5 点船体",Fix,1},
    {"领航员","洗牌时指定一种颜色","新盘保证至少一条该色四连",Fix,1},
    {"潜水员","每战两次，破蟹后可用","两盾、两修或两金收尾",Coin,2},
    {"纵火手","每一段成功的续连","额外灼烧海兽 4 点",Shot,2},
    {"绘图师","一笔满 6 格恢复 3 船体","每战首次再回 1 点法力",Coin,2},
    {"捕鲸手","遭遇强敌或首领时","每笔首段炮弹额外 5 伤",Shot,2},

    {"潮汐罗盘","每战多洗一次，新旧盘任选","选回原盘也消耗洗牌次数",Ward,0},
    {"红火药桶","每枚炮弹伤害 +1","先计算单发，再算续炮",Shot,0},
    {"沉铁锚","每战前两回合","自动获得 4 点护盾",Ward,0},
    {"白鲸船首","立即增加 9 点船体上限","并恢复 9 点船体",Fix,0},
    {"六分仪","一次连线达到 7 格","对海兽追加 5 点伤害",Shot,0},
    {"金甲蟹壳","每破一蟹恢复 4 船体","每战首次再回 1 点法力",Coin,0},
    {"古鲸龙骨","出手前船体不超过一半","这回合自动获得 4 点护盾",Ward,1},
    {"海商金印","出手前每持有 5 金币","额外造成 1 伤，最多 6 伤",Coin,1},
    {"返魂钟","整次航行可抵消一次沉没","抵消后船体恢复至 10 点",Fix,1},
    {"捕蟹网","每笔首只破蟹可跳到两格内","从落点续连同色至少 3 枚",Shot,1},
    {"铜镜盾","每格挡 2 点反击 1 伤","可以和铁卫的反击叠加",Ward,2},
    {"不灭提灯","每一段成功的续连","恢复 3 船体并追加 4 伤",Fix,2},

    {"余烬引信","破蟹未续炮，下笔首段炮","追加 6 伤，不叠加",Shot,0},
    {"贯穿弹头","每笔首只蟹需打够蟹血","破蟹不消耗炮伤",Shot,0},
    {"火力掩护","破蟹续炮每枚 +1 伤 +1 盾","每笔最多各加 4 点",Shot,1},
    {"开花弹","单段从第 4 炮起每枚 +2","每段最多额外 +4 炮伤",Shot,0},
    {"压制炮栓","单段 4 炮本笔海兽攻击 -4","满 6 炮改为 -5，不叠加",Shot,0},
    {"蓄力炮镜","未连炮，下笔首段炮伤 +5","三炮也触发四炮被动",Shot,2},

    {"撞角","连盾挡下全部来袭","额外反击 6 点",Ward,0},
    {"逆浪旗","连盾每挡 2 存 1 炮伤","下段炮用，取高，最多 6",Ward,0},
    {"回声铁壁","连续出盾或破蟹续盾时","有格挡则额外反击 3 点",Ward,1},
    {"蓄压舱","开战得 4 盾，剩余新盾","留一回合，最多 6 点",Ward,0},
    {"回膛铆钉","铁卫被动反击后","下笔连炮自动获得 7 盾",Ward,2},
    {"铁索浮桥","连修得 3 盾并反击，续修全反","炮配三修可绕过增援甲",Fix,0},

    {"雇佣炮艇","每战首次续金，每枚 3 伤","最多 9 伤，不扣法力",Coin,0},
    {"金箔装甲","每连 1 枚金币得 1 护盾","每笔最多 6 点",Ward,0},
    {"悬赏令","连金下笔炮或续金 +6 伤","每战首次再回 1 点法力",Coin,1},
    {"商会分红","每战首次施放中档或高档","施放后返还 2 点法力",Coin,0},
    {"海险契约","持 10 金连金多得 4 盾","濒死花 10 金复活至 6 血一次",Fix,0},
    {"黄金舰队","连金前每 7 金 +1 伤 +1 盾","最多各加 4 点，不扣金",Coin,2},

    {"校炮手","隔一杂色直连两炮，改为炮","开战可用，停炮一笔后恢复",Shot,3},
    {"守舷手","连盾与来袭相差不超 2 点","补至全挡，额外反击 6 点",Ward,3},
    {"封舱手","破蟹存壳，下次本色起手","首段获续连强化，用壳不存",Coin,3},
    {"轮机长","连续三笔起色各不相同","追加 10 伤，修 4 船体后重计",Fix,3},
    {"逆潮舵","每战一次，连盾后直连炮","各至少三枚，不能再接蟹",Ward,3},
    {"熔金炮","施法存 1 到 3 弹，最多 3","不施法连炮每弹 +3 伤穿 2",Coin,3},
    {"急修沙漏","每战首次受损时单连三修","只算基础修理，不耗回合",Fix,3},
    {"折叠海图","每笔可跨边一次，横或竖","点选对边同色，不能跨蟹",Shot,3}
};
const char* branchName(int id) {
    const char* const names[][2]={{"压制","连射"},{"盾反","轮转"},{"赏金","积财"}};
    return branchOf(id)<0?"":names[(id-CommonCount)/PerCaptain][branchOf(id)];
}
int branchItem(int who,int branch,int slot) {
    // Show both starters before the one unlock, regardless of save ID order.
    for(int tier=0;tier<=2;++tier)for(int i=exclusive(who);i<exclusive(who+1);++i)
        if(branchOf(i)==branch && perks[i].tier==tier && !slot--)return i;
    return -1;
}
int unlockItem(int who,int tier) {
    for(int i=exclusive(who);i<exclusive(who+1);++i)if(perks[i].tier==tier)return i;
    return -1;
}
// The first eight are ordinary hunts. 8 and 9 are the two elite encounters.
const Foe foes[FoeCount]={
    {"裂潮兽",12,{8,3,5},NoTalent},
    {"灯眼鳗",30,{3,4,10},Charge},
    {"盗帆鸥",25,{5,4,7},Plunder},
    {"锚背龟",28,{4,6,8},Bulwark},
    {"墨潮乌贼",27,{4,5,4},Arrival},
    {"锯齿鲨",32,{7,3,8},NoTalent},
    {"金须鳐",34,{5,7,4},Plunder},
    {"铁壳螺",36,{6,4,5},Bulwark},
    {"深渊巨钳",44,{5,7,9},Arrival},
    {"沉舰鲸",44,{5,10,6},Bulwark},
    {"夜潮之主",70,{7,10,6},Arrival},
    {"火刺豚",30,{10,4,11},Needles},
    {"彩灯水母",30,{4,9,5},Siphon},
    {"铁拳虾",43,{6,14,15},FollowUp},
    {"幽帆号",46,{11,13,12},FogVolley}
};
Perk currentPerk(int id) {
    auto p=perks[id];
    switch(id) {
        case Gunboat:p.line1="每战首次续金，每枚 2 伤";p.line2="最多 8 伤，不扣法力";break;
        case Bounty:p.line1="连金下笔炮或续金 +5 伤";break;
        case Ram:p.line1="连盾全挡反击 +6";p.line2="未全挡但挡满 10 则 +5";break;
        case WaveFlag:p.line2="下段炮用，取高，最多 5";break;
        case Rivets:p.line2="下笔连炮自动获得 6 盾";break;
        case Echo:p.line2="有格挡 +3 反击，挡满 12 改 +5";break;
        default:break;
    }
    return p;
}
Perk Run::perkInfo(int id) const {
    auto p=trialRules() || stage==Idle?currentPerk(id):perks[id];
    if(!heirloomRules() && stage!=Idle && (id==WaveFlag || id==Rivets))p=perks[id];
    if(!linkRules() && stage!=Idle) {
        switch(id) {
        case Penetrator:p.line1="单段 4 炮本笔海兽攻击 -3";p.line2="满 6 炮改为 -4，不叠加";break;
        case Tank:p.line1="开战得 5 盾，剩余新盾";break;
        case IronBridge:p.line1="连修得 4 盾，触发铁卫反击";p.line2="续修按格挡全额反击";break;
        case Purser:p.line1="每战首次单段连够 4 金";p.line2="额外回复 2 点法力";break;
        case GunnerMate:p.line1="破蟹后续接一段炮弹";p.line2="这一段再加 5 点炮伤";break;
        case Boarding:p.line1="每连出一段金币";p.line2="对海兽造成 5 点伤害";break;
        case Lucky:p.line1="战斗胜利时";p.line2="额外获得 5 金币";break;
        case Pearl:p.line1="每战首次连盾";p.line2="额外回复 1 点法力";break;
        case Helmsman:p.line1="本场第一次洗牌后";p.line2="直接恢复 6 点船体";break;
        case Diver:p.line1="每战首次击破甲板蟹";p.line2="额外回复 1 点法力";break;
        case Compass:p.line1="每场战斗可多洗牌一次";p.line2="洗牌不消耗回合";break;
        case Smelter:p.line1="恰好四金且不施放技能";p.line2="本笔 4 点基础法力变 8 伤";break;
        }
    }
    if(!manaRules() && stage!=Idle) {
        switch(id) {
        case Ledger:p.line1="连金前每 10 金 +1 伤 +1 盾";break;
        case Insurance:p.line1="持 10 金连金多得 2 盾";break;
        case Purser:p.line1="单段连够 4 枚金币";p.line2="这一段多得 3 金币";break;
        case Pearl:p.line1="每连出一段护盾";p.line2="同时获得 2 金币";break;
        case Diver:p.line1="每击破一只甲板蟹";p.line2="额外打捞 3 金币";break;
        case Cartographer:p.line1="一笔消除至少 6 格";p.line2="恢复 3 船体，再得 2 金币";break;
        case Scarab:p.line1="每击破一只甲板蟹";p.line2="恢复 4 船体，获得 4 金币";break;
        case Gunboat:p.line1="每战首次续金，每 2 金";p.line2="追加 3 伤，至多 9，不扣金";break;
        case Bounty:p.line1="连金后下笔炮 +6 伤 +3 金";p.line2="破蟹续金当笔兑现一次";break;
        case Invoice:p.line1="连金币额外得 2 金";p.line2="破蟹续金改为额外 4 金";break;
        case Smelter:p.line1="恰好连四金，最多熔 6 金";p.line2="每金 2 伤，额外收入保留";break;
        }
    }
    if(!tideRules()) {
        switch(id) {
        case SignalFlag:p.line2="每笔最多各加 3 点";break;
        case Burst:p.line2="每段最多额外 +6 炮伤";break;
        case Penetrator:p.line2="满 6 炮改为 -6，不叠加";break;
        case Ram:p.line2="额外反击 4 点";break;
        case Tank:p.line1="开战得 4 盾，剩余新盾";break;
        case Rivets:p.line2="下笔连炮自动获得 6 盾";break;
        case Ledger:p.line2="最多各加 3 点，不扣金";break;
        }
    }
    return p;
}
const char* const tactics[FoeCount]={
    "连三炮击破甲板蟹，再选颜色续连",
    "前两回合同色四连，第三击降低 5",
    "第二击夺 3 金，下一笔命中可夺回",
    "第二回合护甲 4，破蟹可卸甲",
    "每轮召来一只甲板蟹，最多两只",
    "首尾猛攻，在第二回合补给",
    "船体受伤时掠夺 2 金",
    "每回合护甲 2，反击可穿透",
    "首击召蟹，第三击每只蟹来袭 +5",
    "每轮护甲 2，第二击重创船体",
    "半血后第三击蓄势，续连可打断",
    "第一、三击刺雨，整笔恰好三炮减伤 7",
    "第二击吸潮，按船体受伤量回血，最多 6",
    "第二、三击追拳，换起手颜色减伤 8",
    "每轮召蟹，破蟹续连卸甲并减伤 8"
};
} // namespace mh
