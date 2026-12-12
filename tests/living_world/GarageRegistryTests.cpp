#include "GarageRegistry.h"
#include <iostream>
#include <limits>
#include <string>
#include <vector>

#define CHECK(x) do { if (!(x)) { std::cerr << "FAIL " << #x << " line " << __LINE__ << '\n'; return 1; } } while (false)

int main() {
    using namespace livingworld;
    GarageRegistry garage;
    CHECK(garage.Register(411, "CJ's Infernus", "sa-001", "Vinewood", {10.f, 20.f, 2.f}) == 1);
    CHECK(garage.Records().front().plate == "SA-001");
    CHECK(!garage.Register(411, "Duplicate", "SA-001", "Vinewood", {0, 0, 0}));
    CHECK(!garage.Register(411, "Invalid", "UNSAFE/1", "Vinewood", {0, 0, 0}));
    CHECK(!garage.Register(411, "Broken", "LW-999", "Vinewood",
                           {std::numeric_limits<float>::quiet_NaN(), 0, 0}));
    CHECK(garage.NextId() == 2);
    CHECK(!garage.MarkParked(1, 411, {10.f,20.f,2.f}, false, false, true));
    CHECK(!garage.MarkParked(1, 400, {10.f,20.f,2.f}, true, false, true));
    CHECK(!garage.MarkParked(1, 411, {10.f,20.f,2.f}, true, true, true));
    CHECK(!garage.MarkParked(1, 411, {11.f,20.f,2.f}, true, false, false)); // Same model, wrong live car.
    CHECK(garage.MarkParked(1, 411, {1000.f,20.f,2.f}, true, false, true)); // Moved far away.
    CHECK(garage.Records().front().lastPosition[0] == 1000.f);
    CHECK(garage.MarkParked(1, 411, {2000.f,1000.f,2.f}, true, false, true));
    CHECK(garage.Records().front().lastPosition[1] == 1000.f);
    CHECK(!garage.MarkParked(1, 411, {std::numeric_limits<float>::quiet_NaN(),0.f,0.f}, true, false, true));
    CHECK(garage.Records().front().parkedAtSavedSpot);
    CHECK(garage.MarkUnparked(1));
    CHECK(!garage.Records().front().parkedAtSavedSpot);
    CHECK(garage.AssignGarage(1, "Garage de CJ"));
    CHECK(!garage.AssignGarage(200, "Garage"));
    CHECK(!garage.AssignGarage(1, ""));
    CHECK(garage.Records().front().garage == "Garage de CJ");
    CHECK(garage.Register(506, "Cheetah", "sa-002", "Grove Street", {1, 2, 3}) == 2);
    CHECK(garage.AddTrunkItem(1, "First aid", 3));
    CHECK(garage.AddTrunkItem(1, "FIRST AID", 2));
    CHECK(garage.Records().front().trunk.size() == 1);
    CHECK(garage.Records().front().trunk.front().quantity == 5);
    CHECK(!garage.AddTrunkItem(1, "First aid", 95));
    CHECK(!garage.AddTrunkItem(1, "", 1));
    CHECK(!garage.RemoveTrunkItem(1, "First aid", 6));
    CHECK(garage.RemoveTrunkItem(1, "first aid", 4));
    CHECK(garage.Records().front().trunk.front().quantity == 1);
    CHECK(garage.RemoveTrunkItem(1, "First aid", 1));
    CHECK(garage.Records().front().trunk.empty());
    CHECK(!garage.RemoveTrunkItem(1, "First aid", 1));
    CHECK(garage.AddTrunkItem(1, "Flashlight", 1));
    auto snapshot = garage.Records();
    auto corrupt = snapshot;
    corrupt[1].plate = "SA-001";
    CHECK(!garage.Restore(std::move(corrupt)));
    CHECK(garage.Records().size() == 2);
    corrupt = snapshot;
    corrupt[0].id = 0;
    CHECK(!garage.Restore(std::move(corrupt)));
    corrupt = snapshot;
    corrupt[0].trunk.push_back({"FLASHLIGHT", 2});
    CHECK(!garage.Restore(std::move(corrupt)));
    CHECK(garage.Restore(snapshot));
    CHECK(garage.NextId() == 3);

    GarageRegistry persisted;
    CHECK(persisted.Restore(snapshot, 90)); // Persisted ID counter survives reload.
    CHECK(persisted.NextId() == 90);
    CHECK(!persisted.Restore(snapshot, 2)); // Must exceed all existing IDs.
    CHECK(!persisted.Restore(snapshot, 1'000'002)); // Counter ceiling.
    CHECK(persisted.NextId() == 90); // Invalid restore does not change state.
    CHECK(persisted.Remove(2));
    CHECK(persisted.Register(506, "New car", "LW-090", "Test", {0.f, 0.f, 0.f}) == 90);
    CHECK(persisted.NextId() == 91);
    CHECK(persisted.Restore(persisted.Records(), 91));
    CHECK(persisted.NextId() == 91);
    CHECK(garage.Remove(1));
    CHECK(!garage.Remove(1));
    CHECK(garage.Records().size() == 1);
    for (int i = 0; i < 31; i++) {
        CHECK(garage.Register(400 + i, "Test car",
                              std::string("LW-") + std::to_string(i + 100), "Test", {0, 0, 0}));
    }
    CHECK(garage.Records().size() == GarageRegistry::MaxRecords);
    CHECK(!garage.Register(400, "Over limit", "LW-LAST", "Test", {0, 0, 0}));
    GarageRegistry empty;
    CHECK(empty.Restore({}));
    CHECK(empty.NextId() == 1);
}
