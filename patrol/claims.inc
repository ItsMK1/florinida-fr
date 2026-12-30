// Which people and cars FFR is handling, for other mods in the same game (the voice mod reads it through
// FfrPersonClaimedV1). Everything here lives on the script thread; a caller on another thread is told "claimed".
std::atomic<DWORD> scriptThread{0};
bool ownCar(Entity e){
    return e.valid() && (e==transport || e==lastFleetCar || e==incidentVehicle || e==trafficStop.vehicle || e==reservedTransportCar() ||
        e==recoveryUnit.unit || e==transportUnit.car || badDrivers.holds(e) || responders.unitCar(e) ||
        (activeScene && std::find(activeScene->sceneCars.begin(),activeScene->sceneCars.end(),e)!=activeScene->sceneCars.end()));
}
bool ownPerson(Ped p){
    return p.valid() && (underOrder(p) || isIncidentPed(p) || isIncidentCivilian(p) || heldForEms(p) || heldAtStop(p) || underTreatment(p) ||
        serviceCrew(p) || p==trafficStop.driver || badDrivers.holds(p) || p==medicalScene.patient || p==reportedPerson || p==pickupSubject);
}
// 1: FFR's own, only talk to them. 2: the player is on duty.
int claimState(Entity e){
    bool duty;
    {std::lock_guard<std::mutex> lock(gate);duty=desired.duty;}
    const int on=duty?2:0;
    if(!e.valid())return on;
    if(scriptThread && scriptThread!=GetCurrentThreadId())return on|1;
    if(ownPerson(e) || ownCar(e))return on|1;
    // Anyone riding in one of these cars, except the officer.
    if(!duty || !exists(e) || vh::invoke<bool>(RecoveryUnit::isVehicle,e) || IS_PED_A_PLAYER(e))return on;
    return on|int(ownCar(GET_VEHICLE_PED_IS_USING(e,FALSE)));
}
