import Toybox.Application;
import Toybox.Lang;
import Toybox.WatchUi;

class AviatorGmtApp extends Application.AppBase {

    private var _view = null;

    function initialize() {
        AppBase.initialize();
    }

    function getInitialView() {
        _view = new AviatorGmtView();
        return [_view];
    }

    //! Called when the user changes settings in Garmin Connect / Express.
    function onSettingsChanged() {
        if (_view != null) {
            _view.loadSettings();
        }
        WatchUi.requestUpdate();
    }
}
