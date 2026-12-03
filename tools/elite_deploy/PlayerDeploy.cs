using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Threading;
using Frosty.Core;
using Frosty.Core.Mod;
using FrostySdk.Ebx;
using FrostySdk.IO;
using FrostySdk.Managers;

namespace BF1EliteDeploy {
internal static partial class Deploy {
    static readonly string[] Factions = {"AHU","UK","GER","USA","OTM","ITA","FRA","RUS","BOL","UKG","OTT","UKM"};
    internal sealed class FieldKit {
        internal EbxAssetEntry Entry;
        internal PointerRef Primary;
        internal BFCustomizeSoldierEntityData Apply;
    }

    static FieldKit[] FieldKits(AssetManager am) {
        var result=new FieldKit[Kinds.Length];
        for(int k=0;k<result.Length;k++) {
            string directory=PickupDirectories[k];
            var entry=Entry(am,directory+PayloadNames[k]);
            var asset=Read(am,entry);
            var pickup=Read(am,Entry(am,directory+"fieldkit_"+Kinds[k].ToLowerInvariant()+"_nongroupable_autogen_gen4"));
            var apply=pickup.Objects.OfType<BFCustomizeSoldierEntityData>().Single();
            var primary=((CustomizeSoldierData)asset.RootObject).Weapons.Single(w=>w.Slot==WeaponSlot.WeaponSlot_0).Weapon;
            CheckPickup(pickup,apply,asset,am.GetEbxEntry(primary.External.FileGuid),k);
            Need(!apply.AutoPreloadOnCreation,"原版职业不能在普通士兵创建时预载："+Kinds[k]);
            result[k]=new FieldKit {Entry=entry,Primary=primary,Apply=apply};
        }
        return result;
    }

    internal static CustomizationUnlockParts PrimaryMenu(VeniceSoldierCustomizationAsset kit) {
        var table=kit.WeaponTable.Internal as CustomizationTable;
        Need(table!=null && table.UnlockParts.Count>0,"多人职业缺少原版主武器表："+kit.Name);
        var part=table.UnlockParts[0].Internal as CustomizationUnlockParts;
        Need(part!=null && part.UICategorySid.ToString()=="ID_M_SOLDIER_PRIMARY" &&
            part.DefaultSelectionIndex<part.SelectableUnlocks.Count,"多人职业的原版主槽无效："+kit.Name);
        return part;
    }

    internal static void AppendPlayerChoices(EbxAsset support,FieldKit[] kits) {
        var kit=(VeniceSoldierCustomizationAsset)support.RootObject;
        Need(Names.Equals(kit.KitId.ToString(),"support") && kit.Category==PlayerKitCategory.PlayerKitCategory_Default,
            "支援兵不是原版普通职业："+kit.Name);
        var slot=PrimaryMenu(kit);
        foreach(var item in kits) {
            Need(!slot.SelectableUnlocks.Contains(item.Primary),"支援兵已包含本次精英选项："+kit.Name);
            slot.SelectableUnlocks.Add(item.Primary);
            support.AddDependency(item.Primary.External.FileGuid);
        }
    }

    static void ValidateTeam(AssetManager am,BFTeamData team,EbxAssetEntry soldier,EbxAssetEntry support,FieldKit[] kits,string faction) {
        Need(team.Soldier.Type==PointerRefType.External && team.Soldier.External.FileGuid==soldier.Guid &&
            team.SoldierCustomization.Any(x=>x.Type==PointerRefType.External && x.External.FileGuid==support.Guid),
            "阵营没有授权此多人士兵或支援兵："+faction);
        for(int k=0;k<kits.Length;k++) {
            var elite=Entry(am,"Gameplay/Kits/"+faction+Kinds[k]);
            var asset=Read(am,elite);
            var kit=(VeniceSoldierCustomizationAsset)asset.RootObject;
            var slot=PrimaryMenu(kit);
            Need(team.SoldierCustomization.Any(x=>Match(x,elite.Guid,asset.RootInstanceGuid)) &&
                kit.Category==PlayerKitCategory.PlayerKitCategory_Hero && Names.Equals(kit.KitId.ToString(),Kinds[k]) &&
                slot.SelectableUnlocks[(int)slot.DefaultSelectionIndex].Equals(kits[k].Primary),
                "此精英主武器不是阵营原版授权的默认装备："+kit.Name);
        }
    }

    // The stock 0.2 s restriction timer forwards this soldier's player context. The two
    // outgoing impulses match the order in the game's own field-kit weapon tests.
    internal static void SetPlayerGrant(EbxAsset graph,EbxAsset stockGameplay,FieldKit[] kits,Guid[] supportVisuals) {
        var bp=(LogicPrefabBlueprint)graph.RootObject;
        var source=(LogicPrefabBlueprint)stockGameplay.RootObject;
        var delay=graph.Objects.OfType<DelayEntityData>().Single();
        var restriction=graph.Objects.OfType<InputRestrictionEntityData>().Single();
        Need(delay.Realm==Realm.Realm_Server && delay.Delay>0 && restriction.ApplyRestrictionsToSpecificPlayer &&
            HasWire(bp,Face(bp),OnSpawned,delay,Hash("Restart")) && HasWire(bp,delay,Hash("Out"),restriction,Hash("Deactivate")),
            "出生子图缺少原版携带持有人身份的服务器定时事件。");
        var stockOnce=stockGameplay.Objects.OfType<EventSplitterEntityData>().First(x=>x.Realm==Realm.Realm_Server && x.RunOnce);
        var once=new EventSplitterEntityData {Flags=stockOnce.Flags,Realm=Realm.Realm_Server,RunOnce=true};
        AddPlayerNode(graph,bp,once);
        Wire(bp,delay,Hash("Out"),once,Hash("Impulse"));
        var originals=stockGameplay.Objects.OfType<UnlockEntityData>().ToArray();
        var roleChecks=new HashSet<object>(source.PropertyConnections.Where(e=>e.Source.Internal is UnlockEntityData &&
            ((UnlockEntityData)e.Source.Internal).ContextPlayerQueryType==UnlockEntityPlayerQueryType.UnlockEntityPlayerQueryType_AllWeaponUnlocks).Select(e=>e.Target.Internal));
        var visualQuery=originals.First(q=>q.Realm==Realm.Realm_Server && q.ContextPlayer && !q.InvertTest);
        var visualBool=stockGameplay.Objects.OfType<CompareBoolEntityData>().First(x=>!roleChecks.Contains(x));
        CompareBoolEntityData support=null;
        foreach(var kit in kits) {
            Guid id=kit.Primary.External.ClassGuid;
            var stockQuery=originals.Single(q=>q.ContextPlayer &&
                !q.InvertTest && !q.ServerUsePrevIfNoCurrChar && q.ContextPlayerQueryType==UnlockEntityPlayerQueryType.UnlockEntityPlayerQueryType_AllWeaponUnlocks &&
                q.Realm==Realm.Realm_ClientAndServer && q.UnlockGuids.Contains(id));
            var property=source.PropertyConnections.Single(x=>Eq(x.Source,stockQuery) && x.Target.Internal is CompareBoolEntityData);
            var stockBool=(CompareBoolEntityData)property.Target.Internal;
            var incoming=source.EventConnections.Single(x=>Eq(x.Target,stockQuery) && x.Source.Internal is EventSplitterEntityData);
            Need(HasWire(source,incoming.Source.Internal,incoming.SourceEvent.Id,stockBool,Hash("In")) &&
                incoming.SourceEvent.Id==Hash("OnImpulse"),"原版职业判定缺少按玩家查询装备的服务器分支。");
            if(support==null) {
                Need(supportVisuals.Length>0,"玩家模式没有阵营授权的支援兵外观。");
                support=AddPlayerTest(graph,bp,once,incoming.SourceEvent.Id,visualQuery,visualBool,property,incoming.TargetEvent.Id,
                    UnlockEntityPlayerQueryType.UnlockEntityPlayerQueryType_VisualUnlocks,supportVisuals);
            }
            var check=AddPlayerTest(graph,bp,support,Hash("OnTrue"),stockQuery,stockBool,property,incoming.TargetEvent.Id,
                stockQuery.ContextPlayerQueryType,new[]{id});
            var award=new EventSplitterEntityData {Flags=((EventSplitterEntityData)incoming.Source.Internal).Flags,
                Realm=Realm.Realm_Server,RunOnce=true};
            var apply=new BFCustomizeSoldierEntityData {Flags=kit.Apply.Flags,Realm=Realm.Realm_Server,
                KitOverride=kit.Apply.KitOverride,CustomizeSoldierData=kit.Apply.CustomizeSoldierData,
                AutoPreloadOnCreation=kit.Apply.AutoPreloadOnCreation};
            AddPlayerNode(graph,bp,award); AddPlayerNode(graph,bp,apply);
            Wire(bp,check,Hash("OnTrue"),award,Hash("Impulse"));
            Wire(bp,award,Hash("OnImpulse"),apply,Apply);
        }
        graph.Update();
    }

    static CompareBoolEntityData AddPlayerTest(EbxAsset graph,LogicPrefabBlueprint bp,DataBusPeer trigger,int evt,
        UnlockEntityData stockQuery,CompareBoolEntityData stockBool,PropertyConnection binding,int evaluate,
        UnlockEntityPlayerQueryType kind,IEnumerable<Guid> ids) {
        var query=new UnlockEntityData {Flags=stockQuery.Flags,Realm=Realm.Realm_Server,ContextPlayer=true,
            ContextPlayerQueryType=kind,Logic=UnlockEntityLogic.UnlockEntityLogic_OR};
        query.UnlockGuids.AddRange(ids);
        var test=new CompareBoolEntityData {Flags=stockBool.Flags,Realm=Realm.Realm_Server,Bool=false,
            TriggerOnPropertyChange=true,TriggerOnStart=false,AlwaysSend=false};
        AddPlayerNode(graph,bp,query); AddPlayerNode(graph,bp,test);
        bp.PropertyConnections.Add(new PropertyConnection {Source=new PointerRef(query),Target=new PointerRef(test),
            SourceFieldId=binding.SourceFieldId,TargetFieldId=binding.TargetFieldId,Flags=binding.Flags});
        Wire(bp,trigger,evt,query,evaluate);
        Wire(bp,trigger,evt,test,Hash("In"));
        return test;
    }

    static void AddPlayerNode(EbxAsset graph,LogicPrefabBlueprint bp,DataBusPeer node) {
        Need(!graph.Objects.OfType<DataBusPeer>().Any(n=>n.Flags==node.Flags),"出生子图的原版节点标识冲突。");
        graph.AddObject(node);
        bp.Objects.Add(new PointerRef(node));
    }

    internal static void CheckPlayerGrant(EbxAsset graph,FieldKit[] kits,Guid[] supportVisuals) {
        var bp=(LogicPrefabBlueprint)graph.RootObject;
        var delay=graph.Objects.OfType<DelayEntityData>().Single();
        var once=graph.Objects.OfType<EventSplitterEntityData>().Single(s=>HasWire(bp,delay,Hash("Out"),s,Hash("Impulse")));
        var restriction=graph.Objects.OfType<InputRestrictionEntityData>().Single();
        var visual=graph.Objects.OfType<UnlockEntityData>().Single(x=>x.ContextPlayerQueryType==UnlockEntityPlayerQueryType.UnlockEntityPlayerQueryType_VisualUnlocks);
        var support=(CompareBoolEntityData)bp.PropertyConnections.Single(p=>Eq(p.Source,visual)).Target.Internal;
        Need(Names.Equals(bp.Name.ToString(),PostSpawn) && once.RunOnce && once.Realm==Realm.Realm_Server &&
            restriction.ApplyRestrictionsToSpecificPlayer &&
            HasWire(bp,Face(bp),OnSpawned,delay,Hash("Restart")) && HasWire(bp,delay,Hash("Out"),restriction,Hash("Deactivate")) &&
            HasWire(bp,delay,Hash("Out"),once,Hash("Impulse")) && bp.EventConnections.Count(x=>Eq(x.Target,once))==1 &&
            visual.ContextPlayer && !visual.ServerUsePrevIfNoCurrChar && !visual.InvertTest && visual.Realm==Realm.Realm_Server &&
            visual.UnlockGuids.SequenceEqual(supportVisuals) && support.TriggerOnPropertyChange && !support.TriggerOnStart &&
            HasWire(bp,once,Hash("OnImpulse"),support,Hash("In")) &&
            graph.Objects.OfType<UnlockEntityData>().Count()==kits.Length+1 && graph.Objects.OfType<BFCustomizeSoldierEntityData>().Count()==kits.Length &&
            !graph.Objects.OfType<PlayerIteratorEntityData>().Any(), "玩家出生配发子图范围错误。");
        foreach(var kit in kits) {
            var q=graph.Objects.OfType<UnlockEntityData>().Single(x=>x.UnlockGuids.SequenceEqual(new[]{kit.Primary.External.ClassGuid}));
            var data=bp.PropertyConnections.Single(x=>Eq(x.Source,q)); var test=(CompareBoolEntityData)data.Target.Internal;
            var apply=graph.Objects.OfType<BFCustomizeSoldierEntityData>().Single(x=>Names.Equals(x.KitOverride.ToString(),kit.Apply.KitOverride.ToString()));
            var award=(EventSplitterEntityData)bp.EventConnections.Single(x=>Eq(x.Target,apply)).Source.Internal;
            var outputs=bp.EventConnections.Where(x=>Eq(x.Source,support) && x.SourceEvent.Id==Hash("OnTrue")).ToList();
            int query=outputs.FindIndex(x=>Eq(x.Target,q)),compare=outputs.FindIndex(x=>Eq(x.Target,test));
            Need(query>=0 && compare==query+1 && q.Realm==Realm.Realm_Server && q.ContextPlayer && !q.ServerUsePrevIfNoCurrChar &&
                !q.InvertTest && q.ContextPlayerQueryType==UnlockEntityPlayerQueryType.UnlockEntityPlayerQueryType_AllWeaponUnlocks &&
                test.Realm==Realm.Realm_Server && !test.Bool && test.TriggerOnPropertyChange && !test.TriggerOnStart &&
                apply.Realm==Realm.Realm_Server && !apply.AutoPreloadOnCreation && apply.CustomizeSoldierData.Equals(kit.Apply.CustomizeSoldierData) &&
                award.RunOnce && award.Realm==Realm.Realm_Server && HasWire(bp,test,Hash("OnTrue"),award,Hash("Impulse")) &&
                bp.EventConnections.Count(x=>Eq(x.Target,award))==1 && HasWire(bp,award,Hash("OnImpulse"),apply,Apply),
                "玩家选择与当前持有人的原版配发套装不匹配。");
        }
    }

    static void CheckPlayerMenu(EbxAsset original,EbxAsset edited,FieldKit[] kits,bool fromPackage=false) {
        var old=(VeniceSoldierCustomizationAsset)original.RootObject;
        var next=(VeniceSoldierCustomizationAsset)edited.RootObject;
        var a=PrimaryMenu(old); var b=PrimaryMenu(next);
        Need(original.FileGuid==edited.FileGuid && original.RootInstanceGuid==edited.RootInstanceGuid &&
            old.KitId.Equals(next.KitId) && old.Category==next.Category && old.AllowedAsClientAuthorative==next.AllowedAsClientAuthorative &&
            a.DefaultSelectionIndex==b.DefaultSelectionIndex && b.SelectableUnlocks.SequenceEqual(a.SelectableUnlocks.Concat(kits.Select(k=>k.Primary))),
            "支援兵原菜单、默认项或职业权限回读失败："+old.Name);
        b.SelectableUnlocks.RemoveRange(a.SelectableUnlocks.Count,kits.Length);
        try {
            byte[] baseline=fromPackage?RoundTripBaseline(original):Canonical(original);
            Need(baseline.SequenceEqual(Canonical(edited)),"移除五个选项后，支援兵的原版配装数据发生改变："+old.Name);
        } finally {b.SelectableUnlocks.AddRange(kits.Select(k=>k.Primary));}
    }

    internal static void ExportPlayer(string path) {
        var am=App.AssetManager;
        var kits=FieldKits(am);
        var post=Entry(am,PostSpawn); var graph=Read(am,post); var soldier=Entry(am,Soldier);
        var edits=new Dictionary<EbxAssetEntry,EbxAsset> {{post,graph}};
        var supports=new Dictionary<EbxAssetEntry,EbxAsset>();
        var visuals=new HashSet<Guid>();
        foreach(string faction in Factions) {
            var entry=Entry(am,"Gameplay/Kits/"+faction+"Support");
            var team=(BFTeamData)Read(am,Entry(am,"Gameplay/Teams/BFTeamData_"+faction)).RootObject;
            ValidateTeam(am,team,soldier,entry,kits,faction);
            var support=Read(am,entry);
            var table=((VeniceSoldierCustomizationAsset)support.RootObject).VisualTable.Internal as CustomizationTable;
            Need(table!=null,"支援兵缺少阵营外观："+faction);
            var looks=table.UnlockParts.Select(p=>p.Internal as CustomizationUnlockParts)
                .Single(p=>p!=null && p.UICategorySid.ToString()=="ID_M_SOLDIER_APPEARANCE").SelectableUnlocks;
            Need(looks.Count>0 && looks.All(x=>x.Type==PointerRefType.External),"支援兵阵营外观不可读取："+faction);
            foreach(var look in looks) visuals.Add(look.External.ClassGuid);
            supports.Add(entry,Read(am,entry));
            AppendPlayerChoices(support,kits); CheckPlayerMenu(supports[entry],support,kits);
            edits.Add(entry,support);
        }
        var supportVisuals=visuals.OrderBy(x=>x).ToArray();
        SetPlayerGrant(graph,Read(am,Entry(am,Gameplay)),kits,supportVisuals); CheckPlayerGrant(graph,kits,supportVisuals);
        var targets=post.EnumerateBundles().Distinct().ToArray();
        Need(targets.Length>0,"玩家出生子图没有所属原版包。");
        WritePlayer(am,path,kits,supportVisuals,post,edits,supports,PlanEquipment(am,kits.Select(k=>k.Entry),targets));
    }

    internal static void WritePlayer(AssetManager am,string path,FieldKit[] kits,Guid[] supportVisuals,EbxAssetEntry post,
        Dictionary<EbxAssetEntry,EbxAsset> edits,Dictionary<EbxAssetEntry,EbxAsset> supports,Dictionary<AssetEntry,List<int>> bundles) {
        var staged=new List<AssetEntry>();
        string tmp=path+"."+Guid.NewGuid().ToString("N")+".partial";
        try {
            foreach(var pair in edits) {staged.Add(pair.Key); am.ModifyEbx(pair.Key.Name,pair.Value);}
            foreach(var pair in bundles) {
                staged.Add(pair.Key);
                foreach(int id in pair.Value) pair.Key.AddToBundle(id);
            }
            new FrostyProject().WriteToMod(tmp,new ModSettings {Title="BF1 Player Elite Menu",Author="BF1 Bot Patch",
                Category="Gameplay",Version=Version,Description="Optional field kits in the stock Support primary weapon slot, granted to the spawning holder."},false,CancellationToken.None);
            var mod=new FrostyMod(tmp);
            var rows=mod.Resources.Where(r=>r.Type!=ModResourceType.Embedded).ToList();
            Need(mod.NewFormat && mod.GameVersion==App.FileSystem.Head && mod.ModDetails.Version==Version &&
                rows.Count==edits.Count+bundles.Count && rows.All(x=>!x.IsAdded && !x.HasHandler),"玩家包资源范围不符。");
            foreach(var pair in bundles) {
                var row=rows.Single(v=>v.Type==StockType(pair.Key) && Names.Equals(v.Name,pair.Key.Name));
                CheckStockRow(am,row,pair.Key,pair.Value);
            }
            foreach(var entry in edits.Keys) {
                var r=rows.Single(v=>v.Type==ModResourceType.Ebx && Names.Equals(v.Name,entry.Name));
                using(var cas=new CasReader(new MemoryStream(mod.GetResourceData(r))))
                using(var rd=EbxReader.CreateReader(new MemoryStream(cas.Read()),App.FileSystem)) {
                    var got=rd.ReadAsset<EbxAsset>();
                    Need(got.FileGuid==entry.Guid && r.AddedBundles.Count()==0,"玩家包原版资源标识错误。");
                    if(entry==post) CheckPlayerGrant(got,kits,supportVisuals); else CheckPlayerMenu(supports[entry],got,kits,true);
                }
            }
            if(File.Exists(path)) File.Replace(tmp,path,null); else File.Move(tmp,path);
        } finally {
            try {for(int i=staged.Count-1;i>=0;i--) am.RevertAsset(staged[i]);}
            finally {if(File.Exists(tmp)) File.Delete(tmp);}
        }
    }

    internal static void ExportPair(string ai,string player,Action<string,double> progress) {
        string suffix="."+Guid.NewGuid().ToString("N");
        string a=ai+suffix+".partial", b=player+suffix+".partial", backup=ai+suffix+".backup";
        try {
            Export(a,progress);
            ExportPlayer(b);
            PublishPair(a,b,ai,player,backup);
        } finally {
            if(File.Exists(a)) File.Delete(a);
            if(File.Exists(b)) File.Delete(b);
        }
    }

    internal static void PublishPair(string stagedAI,string stagedPlayer,string ai,string player,string backup) {
        // All editor instances exporting into this directory share the same player filename.
        using(new FileStream(player+".publish.lock",FileMode.OpenOrCreate,FileAccess.ReadWrite,FileShare.None,1,FileOptions.DeleteOnClose)) {
            bool hadAI=File.Exists(ai);
            if(hadAI) File.Replace(stagedAI,ai,backup); else File.Move(stagedAI,ai);
            try {
                if(File.Exists(player)) File.Replace(stagedPlayer,player,null); else File.Move(stagedPlayer,player);
            } catch {
                if(hadAI) File.Replace(backup,ai,null); else File.Delete(ai);
                throw;
            }
            if(hadAI) File.Delete(backup);
        }
    }
}
}
