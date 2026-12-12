#pragma once
#include "DirectorPersistence.h"
#include <limits>
#include <stdexcept>

namespace livingworld {

// Generic adapter for the debug module's nlohmann JSON type.
template<class J>
struct DirectorSaveCodec {
    static std::uint64_t UInt(const J& v, std::uint64_t max) {
        if (v.is_number_unsigned()) {
            const auto n = v.template get<std::uint64_t>();
            if (n <= max) return n;
        } else if (v.is_number_integer()) {
            const auto n = v.template get<std::int64_t>();
            if (n >= 0 && static_cast<std::uint64_t>(n) <= max) return static_cast<std::uint64_t>(n);
        }
        throw std::invalid_argument("invalid unsigned integer");
    }
    static std::uint32_t U32(const J& v) {
        return static_cast<std::uint32_t>(UInt(v, std::numeric_limits<std::uint32_t>::max()));
    }
    static float Coord(const J& v) {
        if (!v.is_number()) throw std::invalid_argument("invalid coordinate");
        const auto n = v.template get<double>();
        if (!std::isfinite(n) || std::abs(n) > std::numeric_limits<float>::max())
            throw std::invalid_argument("invalid coordinate");
        return static_cast<float>(n);
    }
    static void Array(const J& v, std::size_t max) {
        if (!v.is_array() || v.size() > max) throw std::invalid_argument("invalid collection");
    }
    static void Object(const J& v, std::size_t count) {
        if (!v.is_object() || v.size() != count) throw std::invalid_argument("invalid object schema");
    }
    template<class P>
    static J Point(P p) { return J::array({p.x,p.y,p.z,p.area}); }
    template<class P>
    static P ReadPoint(const J& v) {
        Array(v,4);
        if (v.size()!=4) throw std::invalid_argument("invalid point");
        return {Coord(v.at(0)),Coord(v.at(1)),Coord(v.at(2)),
            static_cast<int>(UInt(v.at(3),std::numeric_limits<int>::max()))};
    }
    static J Statement(const EstateStatement& s) {
        return J::array({s.gross,s.upkeep,s.payroll,s.household});
    }
    static EstateStatement ReadStatement(const J& v) {
        Array(v,4);
        if (v.size()!=4) throw std::invalid_argument("invalid statement");
        return {UInt(v.at(0),100'000),UInt(v.at(1),4'000'000),
                UInt(v.at(2),320'000),UInt(v.at(3),100'000)};
    }
    static J Encode(const DirectorSaveData& d) {
        const auto& e=d.economy;
        J assets=J::array(), journal=J::array(), contacts=J::array(), offices=J::array(), staff=J::array();
        for (const auto& a:e.assets) assets.push_back({
            {"id",a.id},{"kind",static_cast<unsigned>(a.kind)},{"label",a.label},
            {"price",a.purchasePrice},{"upkeep",a.dailyUpkeep}});
        for (const auto& a:e.journal) journal.push_back({
            {"cycle",a.cycle},{"statement",Statement(a.statement)},{"close",a.closingBalance}});
        for (const auto& c:d.contacts) contacts.push_back({
            {"id",c.id},{"name",c.nickname},{"role",static_cast<unsigned>(c.role)},{"trust",c.trust},
            {"invitation",c.invitation ? J(static_cast<unsigned>(*c.invitation)) : J(nullptr)}});
        for (const auto& o:d.offices) offices.push_back({
            {"id",o.contactId},{"duty",static_cast<unsigned>(o.duty)},{"position",Point(o.position)}});
        for (const auto& s:d.staff) staff.push_back({
            {"id",s.id},{"role",static_cast<unsigned>(s.role)},{"start",s.start},{"end",s.end},
            {"post",Point(s.post)},{"patrol",s.patrol ? Point(*s.patrol) : J(nullptr)},{"salary",s.salary}});
        return J{{"version",1},{"economy",J{{"balance",e.balance},{"nextId",e.nextId},
            {"assets",assets},{"accounting",e.accounting},{"cycles",e.cycles},
            {"pending",e.pending ? Statement(*e.pending) : J(nullptr)},{"journal",journal}}},
            {"nextContactId",d.nextContactId},{"contacts",contacts},
            {"center",d.center ? Point(*d.center) : J(nullptr)},{"offices",offices},
            {"staff",staff},{"household",d.household}};
    }
    static DirectorSaveData Decode(const J& v) {
        if (!v.is_object() || UInt(v.at("version"),1)!=1)
            throw std::invalid_argument("unsupported director version");
        Object(v, v.contains("open") ? 9 : 8);
        if (v.contains("open") && !v.at("open").is_boolean()) throw std::invalid_argument("invalid open flag");
        DirectorSaveData d;
        const auto& e=v.at("economy");
        Object(e,7);
        if (!e.is_object() || !e.at("accounting").is_boolean()) throw std::invalid_argument("invalid economy");
        d.economy.balance=UInt(e.at("balance"),EstateEconomy::MaxBalance);
        d.economy.nextId=U32(e.at("nextId"));
        d.economy.accounting=e.at("accounting").template get<bool>();
        d.economy.cycles=U32(e.at("cycles"));
        if (!e.at("pending").is_null()) d.economy.pending=ReadStatement(e.at("pending"));
        Array(e.at("assets"),EstateEconomy::MaxAssets);
        for (const auto& a:e.at("assets")) {
            Object(a,5);
            d.economy.assets.push_back({
                U32(a.at("id")),static_cast<EstateAssetKind>(UInt(a.at("kind"),3)),
                a.at("label").template get<std::string>(),
                UInt(a.at("price"),EstateEconomy::MaxAssetPrice),UInt(a.at("upkeep"),EstateEconomy::MaxDailyUpkeep)});
        }
        const auto& j=e.at("journal");
        Array(j,d.economy.journal.size());
        if (j.size()!=d.economy.journal.size()) throw std::invalid_argument("invalid journal size");
        for (std::size_t i=0;i<j.size();++i) {
            Object(j.at(i),3);
            d.economy.journal[i]={
                U32(j.at(i).at("cycle")),ReadStatement(j.at(i).at("statement")),
                UInt(j.at(i).at("close"),EstateEconomy::MaxBalance)};
        }
        d.nextContactId=U32(v.at("nextContactId"));
        Array(v.at("contacts"),SocialRelations::MaxContacts);
        for (const auto& c:v.at("contacts")) {
            Object(c,5);
            SocialContact contact{U32(c.at("id")),c.at("name").template get<std::string>(),
                static_cast<SocialRole>(UInt(c.at("role"),4)),static_cast<unsigned>(UInt(c.at("trust"),100)),{}};
            if (!c.at("invitation").is_null())
                contact.invitation=static_cast<SocialInvitation>(UInt(c.at("invitation"),4));
            d.contacts.push_back(std::move(contact));
        }
        if (!v.at("center").is_null()) d.center=ReadPoint<HeadquartersPosition>(v.at("center"));
        Array(v.at("offices"),HeadquartersPolicy::MaxOffices);
        for (const auto& o:v.at("offices")) {
            Object(o,3);
            d.offices.push_back({
                U32(o.at("id")),static_cast<HeadquartersDuty>(UInt(o.at("duty"),4)),
                ReadPoint<HeadquartersPosition>(o.at("position"))});
        }
        Array(v.at("staff"),SocialRelations::MaxContacts);
        for (const auto& s:v.at("staff")) {
            Object(s,7);
            SavedStaff item{U32(s.at("id")),static_cast<StaffRole>(UInt(s.at("role"),7)),
                static_cast<unsigned>(UInt(s.at("start"),23)),static_cast<unsigned>(UInt(s.at("end"),23)),
                ReadPoint<StaffPoint>(s.at("post")),{},UInt(s.at("salary"),10'000)};
            if (!s.at("patrol").is_null()) item.patrol=ReadPoint<StaffPoint>(s.at("patrol"));
            d.staff.push_back(item);
        }
        d.household=UInt(v.at("household"),EstateOperatingCosts::MaxHousehold);
        return d;
    }
};

} // namespace livingworld
