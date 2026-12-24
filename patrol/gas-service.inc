// Arrow Gas, the surveyed point five metres east of the medical patient
// (Responders::ambulanceParking). Service the driver in place, without taking
// over the station workshop or moving a car onto the medical target.
struct ArrowGas {
    static constexpr Vector3 forecourt{-2138.640f,-5226.410f,4.10f,0};
    static constexpr uint64_t fixVehicle=0x562E51A9867EED7Dull,
        setEngine=0x74B9AB107423A466ull, setBody=0x0D73985FAA33551Bull, setTank=0x1C4136B3954D6E71ull,
        getEngine=0xBC4DDF7E6F240053ull, getBody=0x81CC3E91BDEEC47Aull, getTank=0x92AF6741E1A564CAull;
    // Kerosene e185d444, src/fuel.cpp, tested on 1.0.2.1. Tank damage is
    // independent of fuel quantity. Only fill once, never set a minimum level.
    static constexpr uint64_t readFuel=0x9D3825FF88C2ACF0ull,fillFuel=0x27AF2B2CB362AC7Bull;
    Marker pin;
    Vehicle eligible{}; // Published under gate. Recheck on the patrol fiber at key press.

    static Vehicle stoppedDriver(Ped me) {
        if(!exists(me) || IS_PED_DEAD_OR_DYING(me,FALSE))return {};
        const auto car=GET_VEHICLE_PED_IS_USING(me,FALSE);
        if(!exists(car) || IS_ENTITY_DEAD(car) || GET_PED_IN_VEHICLE_SEAT(car,-1)!=me)return {};
        const auto p=position(car);
        if(std::hypot(p.x-forecourt.x,p.y-forecourt.y)<=12.f && std::abs(p.z-forecourt.z)<=3.f &&
           std::abs(GET_ENTITY_SPEED(car))<=.25f)return car;
        return {};
    }
    void update(Ped me,bool duty,unsigned generation) {
        const auto candidate=duty?stoppedDriver(me):Vehicle{};
        {
            std::lock_guard<std::mutex> lock(gate);
            if(generation!=shift)return;
            eligible=candidate;
        }
        pin.update(duty?"Arrow Gas - Repair and refuel":"",forecourt,"blip_style_safehouse",false,"blip_store_gas_station",false,colorTeal);
    }
    struct Gauge {
        float capacity,level;
        bool valid() const {
            return std::isfinite(capacity) && capacity>0 && level>=0 && level<=capacity+.01f;
        }
    };
    static Gauge gauge(Vehicle car) {
        alignas(16) float capacity[4]{},level[4]{-1.f};
        if(vh::runtime.exists(readFuel))vh::invoke<void>(readFuel,car,capacity,level);
        return {capacity[0],level[0]};
    }
    static std::wstring perform(Ped me,Vehicle car) {
        if(!car.valid() || car!=stoppedDriver(me))return L"Stop in the driver seat at Arrow Gas.";
        for(auto id:{fixVehicle,setEngine,setBody,setTank,getEngine,getBody,getTank})
            if(!vh::runtime.exists(id))return L"Vehicle service unavailable on this build.";
        const auto before=gauge(car);
        vh::invoke<void>(fixVehicle,car);
        for(auto id:{setEngine,setBody,setTank})vh::invoke<void>(id,car,1000.f);
        const bool canFill=before.valid() && vh::runtime.exists(fillFuel);
        if(canFill)vh::invoke<void>(fillFuel,car,1.f);
        const auto after=gauge(car);
        const bool full=canFill && after.valid() && std::abs(before.capacity-after.capacity)<.01f &&
            after.level>=after.capacity*.995f;
        const float engine=vh::invoke<float>(getEngine,car),body=vh::invoke<float>(getBody,car),
            tank=vh::invoke<float>(getTank,car);
        const bool repaired=engine>=999.f && body>=999.f && tank>=999.f;
        char line[256];
        sprintf_s(line,"Arrow Gas / engine %.1f body %.1f tank %.1f / fuel %.2f of %.2f to %.2f of %.2f / repair %d full %d",
                  engine,body,tank,before.level,before.capacity,after.level,after.capacity,int(repaired),int(full));
        fleetSample(line);
        if(repaired)return full?L"Arrow Gas | Vehicle repaired and refueled.":L"Arrow Gas | Repaired. Fuel level unconfirmed.";
        return full?L"Arrow Gas | Tank full. Repair unconfirmed.":L"Arrow Gas | Service unconfirmed.";
    }
};
ArrowGas arrowGas;
