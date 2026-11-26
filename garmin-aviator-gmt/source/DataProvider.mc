import Toybox.ActivityMonitor;
import Toybox.Activity;
import Toybox.Lang;
import Toybox.Math;
import Toybox.SensorHistory;
import Toybox.System;
import Toybox.UserProfile;
import Toybox.Weather;

//! Selectable data fields (values of the LeftField / BottomField settings).
module Fields {
    enum {
        BODY_BATTERY = 0,
        HEART_RATE = 1,
        STRESS = 2,
        STEPS = 3,
        CALORIES = 4,
        BATTERY = 5
    }
}

//! Reads the values for the sub-dials and the weather complication.
//! Every getter returns "--" / null when the value is not available.
class DataProvider {

    const NO_VALUE = "--";
    const HR_MIN = 40;          // lower end of the HR gauge
    const CALORIE_SCALE = 3000; // calories that fill the gauge (no goal in the API)

    private var _maxHr = 190;

    function initialize() {
        // maximum heart rate from the user profile (HR zones), if available
        if ((Toybox has :UserProfile) && (UserProfile has :getHeartRateZones)) {
            var zones = UserProfile.getHeartRateZones(UserProfile.HR_ZONE_SPORT_GENERIC);
            if (zones != null && zones.size() > 0) {
                var m = zones[zones.size() - 1];
                if (m != null && m > HR_MIN + 20) {
                    _maxHr = m;
                }
            }
        }
    }

    //! Returns [text, fraction 0..1 or null] for a data field.
    function getField(field) {
        var v = null;
        var frac = null;

        if (field == Fields.BODY_BATTERY) {
            v = latestHistory(:getBodyBatteryHistory);
            if (v != null) { frac = v / 100.0; }
        } else if (field == Fields.HEART_RATE) {
            v = heartRate();
            if (v != null) { frac = (v - HR_MIN).toFloat() / (_maxHr - HR_MIN); }
        } else if (field == Fields.STRESS) {
            v = latestHistory(:getStressHistory);
            if (v != null) { frac = v / 100.0; }
        } else if (field == Fields.STEPS) {
            var info = ActivityMonitor.getInfo();
            if (info != null && info.steps != null) {
                v = info.steps;
                if (info.stepGoal != null && info.stepGoal > 0) {
                    frac = v.toFloat() / info.stepGoal;
                }
            }
        } else if (field == Fields.CALORIES) {
            var am = ActivityMonitor.getInfo();
            if (am != null && am.calories != null) {
                v = am.calories;
                frac = v.toFloat() / CALORIE_SCALE;
            }
        } else {
            var stats = System.getSystemStats();
            if (stats != null && stats.battery != null) {
                v = stats.battery;
                frac = v / 100.0;
            }
        }

        if (v == null) {
            return [NO_VALUE, null];
        }
        if (frac != null) {
            frac = frac < 0.0 ? 0.0 : (frac > 1.0 ? 1.0 : frac);
        }
        return [v.toNumber().toString(), frac];
    }

    //! Current heart rate: live value first, newest history sample as fallback.
    function heartRate() {
        var act = Activity.getActivityInfo();
        if (act != null && act.currentHeartRate != null && act.currentHeartRate > 0) {
            return act.currentHeartRate;
        }
        if (ActivityMonitor has :getHeartRateHistory) {
            var it = ActivityMonitor.getHeartRateHistory(1, true);
            if (it != null) {
                var sample = it.next();
                if (sample != null && sample.heartRate != null
                        && sample.heartRate != ActivityMonitor.INVALID_HR_SAMPLE) {
                    return sample.heartRate;
                }
            }
        }
        return null;
    }

    //! Newest sample of a SensorHistory series (Body Battery, Stress).
    function latestHistory(method) {
        if (!(Toybox has :SensorHistory)) {
            return null;
        }
        var it = null;
        var opts = {:period => 1, :order => SensorHistory.ORDER_NEWEST_FIRST};
        if (method == :getBodyBatteryHistory) {
            if (SensorHistory has :getBodyBatteryHistory) {
                it = SensorHistory.getBodyBatteryHistory(opts);
            }
        } else if (SensorHistory has :getStressHistory) {
            it = SensorHistory.getStressHistory(opts);
        }
        if (it == null) {
            return null;
        }
        var sample = it.next();
        if (sample == null || sample.data == null) {
            return null;
        }
        return sample.data;
    }

    //! Returns [temperatureText, conditionCode or null].
    function getWeather() {
        if (!(Toybox has :Weather)) {
            return [NO_VALUE, null];
        }
        var cc = Weather.getCurrentConditions();
        if (cc == null || cc.temperature == null) {
            return [NO_VALUE, null];
        }
        var t = cc.temperature.toFloat();  // always Celsius
        if (System.getDeviceSettings().temperatureUnits == System.UNIT_STATUTE) {
            t = t * 9.0 / 5.0 + 32.0;
        }
        return [Math.round(t).toNumber().toString() + "°", cc.condition];
    }
}
