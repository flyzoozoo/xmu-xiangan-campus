#include "CampusSession.h"
#include "Dom/JsonObject.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "HAL/FileManager.h"

namespace {
using Json = TSharedPtr<FJsonObject>;
using Values = TArray<TSharedPtr<FJsonValue>>;
FString asset(const TCHAR* name) {return FPaths::ProjectContentDir()/TEXT("Walk")/name;}
Json readJson(const FString& path) {
    FString data;
    Json doc;
    if(!FFileHelper::LoadFileToString(data,*path))return {};
    auto reader=TJsonReaderFactory<>::Create(data);
    return FJsonSerializer::Deserialize(reader,doc)?doc:Json{};
}
FString bookmark(bool test) {
    return FPaths::ProjectSavedDir()/(test?TEXT("CampusCheck/TestWalk.json"):TEXT("LastWalk.json"));
}
bool frame(const Values& input,std::array<double,5>& out) {
    if(input.Num()!=5)return false;
    for(int j=0;j<5;++j){
        if(!input[j]->TryGetNumber(out[j]) || !std::isfinite(out[j]) || std::abs(out[j])>50000.)return false;
    }
    return true;
}
bool sheets(const Json& doc,const TCHAR* key,std::vector<xa::Sheet>& output,bool mapped) {
    const Values* pages=nullptr;
    const Values* windows=nullptr;
    if(!doc || !doc->TryGetArrayField(key,pages) || pages->IsEmpty())return false;
    if(mapped && (!doc->TryGetArrayField(TEXT("windows"),windows) || windows->Num()!=pages->Num()))return false;
    for(int i=0;i<pages->Num();++i){
        xa::Sheet page;
        if(mapped){
            auto win=(*windows)[i]->AsObject();
            if(!win)return false;
            const auto& center=win->GetArrayField(TEXT("center"));
            if(center.Num()!=2)return false;
            page.cx=center[0]->AsNumber();page.cy=center[1]->AsNumber();
            page.scale=win->GetNumberField(TEXT("k"));
            page.inset=win->GetBoolField(TEXT("detail"));
            if(page.scale<=0)return false;
        }
        for(const auto& item:(*pages)[i]->AsArray()){
            auto obj=item->AsObject();
            std::array<double,5> v{};
            if(!obj || !frame(obj->GetArrayField(TEXT("location")),v))return false;
            page.views.push_back({{v[0],v[1],obj->GetBoolField(TEXT("lower"))},v[3],v[4]});
        }
        if((mapped&&page.views.size()!=10) || page.views.empty() || page.views.size()>40)return false;
        output.push_back(std::move(page));
    }
    return true;
}
}

bool FXACampusSession::load() {
    TArray<uint8> buf,policies;
    auto bytes=[](const TArray<uint8>& a){return std::span<const xa::Byte>(a.GetData(),size_t(a.Num()));};
    if(!FFileHelper::LoadFileToArray(buf,*asset(TEXT("Ground.bin"))) || !ground.load(bytes(buf)))return false;
    buf.Empty();
    if(!FFileHelper::LoadFileToArray(buf,*asset(TEXT("Network.bin"))) ||
       !FFileHelper::LoadFileToArray(policies,*asset(TEXT("walkways.z"))) ||
       !roads.load(bytes(buf),bytes(policies)))return false;
    buf.Empty();policies.Empty();
    if(!sheets(readJson(asset(TEXT("stations.json"))),TEXT("tours"),atlas,true) ||
       !sheets(readJson(asset(TEXT("directory.json"))),TEXT("pages"),book,false) ||
       atlas.size()!=9 || book.size()!=4)return false;
    const auto cfg=readJson(asset(TEXT("walk.json")));
    const auto tour=readJson(asset(TEXT("tour.json")));
    if(!cfg || !tour)return false;
    for(const auto& item:cfg->GetArrayField(TEXT("views"))){
        const auto& v=item->AsArray();
        if(v.Num()!=4)return false;
        const size_t n=shortcuts.size();
        shortcuts.push_back({{v[0]->AsNumber(),v[1]->AsNumber(),n==4||n==6},
                             xa::deg(v[2]->AsNumber()),xa::deg(v[3]->AsNumber())});
    }
    for(const auto& item:tour->GetArrayField(TEXT("clips"))){
        const auto obj=item->AsObject();
        if(!obj)return false;
        xa::Clip reel;
        reel.seconds=obj->GetNumberField(TEXT("seconds"));
        obj->TryGetNumberField(TEXT("lens"),reel.lens);
        obj->TryGetBoolField(TEXT("air"),reel.air);
        obj->TryGetBoolField(TEXT("lower"),reel.lower);
        bool show=true;
        if(obj->TryGetBoolField(TEXT("works"),show))reel.works=show;
        for(const auto& row:obj->GetArrayField(TEXT("frames"))){
            std::array<double,5> v{};
            if(!frame(row->AsArray(),v))return false;
            reel.frames.push_back(v);
        }
        if(reel.frames.size()<2 || reel.seconds<=0. || reel.lens<5. || reel.lens>165.)return false;
        clips.push_back(std::move(reel));
    }
    return shortcuts.size()>=7 && !clips.empty() && ground.valid(atlas[0].views[0].p);
}

bool FXACampusSession::save() const {
    const auto& v=pos.pose;
    const auto& p=v.p;
    const auto doc=MakeShared<FJsonObject>();
    doc->SetNumberField(TEXT("version"),1);
    doc->SetNumberField(TEXT("x"),p.x);
    doc->SetNumberField(TEXT("y"),p.y);
    doc->SetNumberField(TEXT("level"),pos.air?std::max(ground.clearance(p),eye-ground.terrain(p)):pos.level);
    doc->SetNumberField(TEXT("az"),v.az);
    doc->SetNumberField(TEXT("pitch"),v.pitch);
    doc->SetBoolField(TEXT("lower"),p.lower);
    doc->SetBoolField(TEXT("flight"),pos.air);
    doc->SetBoolField(TEXT("zoom"),pos.zoom);
    doc->SetBoolField(TEXT("works"),pos.works);
    doc->SetBoolField(TEXT("vivid"),vivid);
    FString text;
    auto writer=TJsonWriterFactory<>::Create(&text);
    if(!FJsonSerializer::Serialize(doc,writer))return false;
    const FString file=bookmark(checkRun);
    const FString tmp=file+TEXT(".tmp");
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(file),true);
    return FFileHelper::SaveStringToFile(text,*tmp,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM) &&
           IFileManager::Get().Move(*file,*tmp,true);
}

bool FXACampusSession::restore() {
    auto doc=readJson(bookmark(checkRun));
    xa::Position next;
    auto& p=next.pose.p;
    bool light=true;
    double version=0.;
    if(!doc || !doc->TryGetNumberField(TEXT("version"),version) || version!=1. ||
       !doc->TryGetNumberField(TEXT("x"),p.x) || !doc->TryGetNumberField(TEXT("y"),p.y) ||
       !doc->TryGetNumberField(TEXT("az"),next.pose.az) || !doc->TryGetNumberField(TEXT("pitch"),next.pose.pitch) ||
       !doc->TryGetNumberField(TEXT("level"),next.level) || !doc->TryGetBoolField(TEXT("lower"),p.lower) ||
       !doc->TryGetBoolField(TEXT("flight"),next.air) || !doc->TryGetBoolField(TEXT("zoom"),next.zoom) ||
       !doc->TryGetBoolField(TEXT("works"),next.works) || !doc->TryGetBoolField(TEXT("vivid"),light))return false;
    if(!(std::abs(p.x)<2500 && std::abs(p.y)<2500 && std::abs(next.pose.az)<36000 &&
       std::abs(next.pose.pitch)<36000 && std::abs(next.level)<1000))return false;
    next.pose.pitch=std::clamp(next.pose.pitch,-89.,89.);
    next.level=std::clamp(next.level,24.,181.);
    if(next.air){
        if(!ground.flight(p) || !ground.chooseLanding(p))return false;
    }else if(!ground.valid(p)){
        auto nearby=ground.land(p,8.);
        if(!nearby)return false;
        p=*nearby;
    }
    clearPath();cancelApproach();jump.reset();
    pos=next;
    travel=0.;cut=true;fast=false;
    setVivid(light);showWorks(next.works);
    return true;
}
