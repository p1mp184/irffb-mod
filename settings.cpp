#include "settings.h"
#include <fstream>
#include <iostream>
#include <string>

HKEY Settings::getSettingsRegKey() {

    HKEY key;
    if (
        RegCreateKeyExW(
            HKEY_CURRENT_USER, SETTINGS_KEY, 0, nullptr,
            REG_OPTION_NON_VOLATILE, KEY_ALL_ACCESS, nullptr, &key, nullptr
        )
    )
        return NULL;
    return key;
    
}

LSTATUS Settings::setRegSetting(HKEY key, wchar_t *name, int val) {
    
    DWORD sz = sizeof(int);
    return RegSetValueExW(key, name, 0, REG_DWORD, (BYTE *)&val, sz);

}

LSTATUS Settings::setRegSetting(HKEY key, wchar_t *name, float val) {

    DWORD sz = sizeof(float);
    return RegSetValueExW(key, name, 0, REG_DWORD, (BYTE *)&val, sz);

}


LSTATUS Settings::setRegSetting(HKEY key, wchar_t *name, bool val) {

    DWORD sz = sizeof(DWORD);
    DWORD dw = val ? 1 : 0;
    return RegSetValueExW(key, name, 0, REG_DWORD, (BYTE *)&dw, sz);

}

int Settings::getRegSetting(HKEY key, wchar_t *name, int def) {

    int val;
    DWORD sz = sizeof(int);

    if (RegGetValue(key, nullptr, name, RRF_RT_REG_DWORD, nullptr, &val, &sz))
        return def;
    else
        return val;

}

float Settings::getRegSetting(HKEY key, wchar_t *name, float def) {

    float val;
    DWORD sz = sizeof(float);

    if (RegGetValue(key, nullptr, name, RRF_RT_REG_DWORD, nullptr, &val, &sz))
        return def;
    else
        return val;

}

bool Settings::getRegSetting(HKEY key, wchar_t *name, bool def) {

    DWORD val, sz = sizeof(DWORD);

    if (RegGetValue(key, nullptr, name, RRF_RT_REG_DWORD, nullptr, &val, &sz))
        return def;
    else
        return val > 0;

}
    
Settings::Settings() {
    memset(ffdevices, 0, MAX_FFB_DEVICES * sizeof(GUID));
    ffdeviceIdx = 0;
    devGuid = GUID_NULL;
}

void Settings::setDevWnd(HWND wnd) { devWnd = wnd; }

void Settings::setFfbWnd(HWND wnd) {
	ffbWnd = wnd;
	//for (int i = 0; i < FFBTYPE_UNKNOWN; i++) {
		//SendMessage(ffbWnd, WM_SETFONT, (WPARAM)(HFONT)GetStockObject(ANSI_VAR_FONT), MAKELPARAM(FALSE, 0));
		SendMessage(ffbWnd, CB_ADDSTRING, 0, LPARAM(ffbTypeString(0)));
		SendMessage(ffbWnd, CB_ADDSTRING, 0, LPARAM(ffbTypeString(2)));

	//}
}
        
void Settings::setMinWnd(sWins_t *wnd) {
    minWnd = wnd; 
    SendMessage(minWnd->trackbar, TBM_SETRANGE, TRUE, MAKELPARAM(0, 100));
}
        
void Settings::setMaxWnd(sWins_t *wnd) { 
    maxWnd = wnd;
    SendMessage(maxWnd->trackbar, TBM_SETRANGE, TRUE, MAKELPARAM(MIN_MAXFORCE, 100));
}

void Settings::setBumpsWnd(sWins_t *wnd) { bumpsWnd = wnd; }
void Settings::setDampingWnd(sWins_t *wnd) { dampingWnd = wnd; }
void Settings::setSopWnd(sWins_t *wnd) { sopWnd = wnd; } 
void Settings::setSopOffsetWnd(sWins_t *wnd) { sopOffsetWnd = wnd; }
void Settings::setUndersteerWnd(sWins_t *wnd) { understeerWnd = wnd; }
void Settings::setUndersteerOffsetWnd(sWins_t *wnd) { understeerOffsetWnd = wnd; }
void Settings::setPwMinWnd(sWins_t* wnd) {
	PwMinWnd = wnd;
	SendMessage(PwMinWnd->trackbar, TBM_SETRANGE, TRUE, MAKELPARAM(0, 100));
}
void Settings::setPwMaxWnd(sWins_t* wnd) {
	PwMaxWnd = wnd;
	SendMessage(PwMaxWnd->trackbar, TBM_SETRANGE, TRUE, MAKELPARAM(0, 100));
}
void Settings::setPwSpMinWnd(sWins_t* wnd) {
	PwSpMinWnd = wnd;
	SendMessage(PwSpMinWnd->trackbar, TBM_SETRANGE, TRUE, MAKELPARAM(0, 300));
}
void Settings::setPwSpMaxWnd(sWins_t* wnd) {
	PwSpMaxWnd = wnd;
	SendMessage(PwSpMaxWnd->trackbar, TBM_SETRANGE, TRUE, MAKELPARAM(0, 300));
}


void Settings::setDamp0Wnd(sWins_t* wnd) {
	Damp0Wnd = wnd;
	SendMessage(Damp0Wnd->trackbar, TBM_SETRANGE, TRUE, MAKELPARAM(0, 100));
}
void Settings::setDamp1Wnd(sWins_t* wnd) {
	Damp1Wnd = wnd;
	SendMessage(Damp1Wnd->trackbar, TBM_SETRANGE, TRUE, MAKELPARAM(0, 100));
}
void Settings::setDamp2Wnd(sWins_t* wnd) {
	Damp2Wnd = wnd;
	SendMessage(Damp2Wnd->trackbar, TBM_SETRANGE, TRUE, MAKELPARAM(0, 100));
}
void Settings::setDamp3Wnd(sWins_t* wnd) {
	Damp3Wnd = wnd;
	SendMessage(Damp3Wnd->trackbar, TBM_SETRANGE, TRUE, MAKELPARAM(0, 100));
}
void Settings::setDamp4Wnd(sWins_t* wnd) {
	Damp4Wnd = wnd;
	SendMessage(Damp4Wnd->trackbar, TBM_SETRANGE, TRUE, MAKELPARAM(0, 300));
}
void Settings::setDamp5Wnd(sWins_t* wnd) {
	Damp5Wnd = wnd;
	SendMessage(Damp5Wnd->trackbar, TBM_SETRANGE, TRUE, MAKELPARAM(0, 300));
}
void Settings::setDamp6Wnd(sWins_t* wnd) {
	Damp6Wnd = wnd;
	SendMessage(Damp6Wnd->trackbar, TBM_SETRANGE, TRUE, MAKELPARAM(0, 100));
}
void Settings::setDamp7Wnd(sWins_t* wnd) {
	Damp7Wnd = wnd;
	SendMessage(Damp7Wnd->trackbar, TBM_SETRANGE, TRUE, MAKELPARAM(0, 100));
}

void Settings::setslrWnd(sWins_t* wnd) {
	slrWnd = wnd;
	SendMessage(slrWnd->trackbar, TBM_SETRANGE, TRUE, MAKELPARAM(1, 200));
}

void Settings::setLatForceSatWnd(sWins_t* wnd) {
	LatForceSatWnd = wnd;
	SendMessage(LatForceSatWnd->trackbar, TBM_SETRANGE, TRUE, MAKELPARAM(0, 300));
}

void Settings::setLatForceMaxWnd(sWins_t* wnd) {
	LatForceMaxWnd = wnd;
	SendMessage(LatForceMaxWnd->trackbar, TBM_SETRANGE, TRUE, MAKELPARAM(0, 300));
}

void Settings::setUseLatForceWnd(HWND wnd) {
	UseLatForceWnd = wnd;
}


void Settings::setUseForceMapWnd(HWND wnd) {
	UseForceMapWnd = wnd;
}

void Settings::setUse360Wnd(HWND wnd) { use360Wnd = wnd; }
void Settings::setReduceWhenParkedWnd(HWND wnd) { reduceWhenParkedWnd = wnd; }
void Settings::setCarSpecificWnd(HWND wnd) { carSpecificWnd = wnd; }
void Settings::setRunOnStartupWnd(HWND wnd) { runOnStartupWnd = wnd; }
void Settings::setStartMinimisedWnd(HWND wnd) { startMinimisedWnd = wnd; }
void Settings::setDebugWnd(HWND wnd) { debugWnd = wnd; }

void Settings::clearFfbDevices() {
    memset(ffdevices, 0, sizeof(ffdevices));
    ffdeviceIdx = 0;
    SendMessage(devWnd, CB_RESETCONTENT, 0, 0);
}

void Settings::addFfbDevice(GUID dev, const wchar_t *name) {
    
    if (ffdeviceIdx == MAX_FFB_DEVICES)
        return;
    ffdevices[ffdeviceIdx++] = dev;
    SendMessage(devWnd, CB_ADDSTRING, 0, LPARAM(name));
    if (devGuid == dev)
        setFfbDevice(ffdeviceIdx - 1);

}

void Settings::setFfbDevice(int idx) {
    if (idx >= ffdeviceIdx)
        return;
    SendMessage(devWnd, CB_SETCURSEL, idx, 0);
    devGuid = ffdevices[idx];
    initDirectInput();
}

bool Settings::isFfbDevicePresent() {
    for (int i = 0; i < ffdeviceIdx; i++)
        if (ffdevices[i] == devGuid)
            return true;
    return false;
}
        
void Settings::setFfbType(int type) {
    if (type >= FFBTYPE_UNKNOWN)
        return;
    ffbType = type;

    SendMessage(ffbWnd, CB_SETCURSEL, ffbType, 0);
    //EnableWindow(
    //    use360Wnd,
    //    ffbType == FFBTYPE_DIRECT_FILTER || ffbType == FFBTYPE_DIRECT_FILTER_720
    //);    
}

bool Settings::setMinForce(int min, HWND wnd) {
    if (min < 0.0f || min > 100.0f)
        return false;
    minForce = min * MINFORCE_MULTIPLIER;
    if (wnd != minWnd->trackbar)
        SendMessage(minWnd->trackbar, TBM_SETPOS, TRUE, min);
    if (wnd != minWnd->value) {
        swprintf_s(strbuf, L"%d", min);
        SendMessage(minWnd->value, WM_SETTEXT, NULL, LPARAM(strbuf));
    }
    return true;
}
 
bool Settings::setMaxForce(int max, HWND wnd) {
    if (max < MIN_MAXFORCE || max > MAX_MAXFORCE)
        return false;
    maxForce = max;
    if (wnd != maxWnd->trackbar)
        SendMessage(maxWnd->trackbar, TBM_SETPOS, TRUE, maxForce);
    if (wnd != maxWnd->value) {
        swprintf_s(strbuf, L"%d", max);
        SendMessage(maxWnd->value, WM_SETTEXT, NULL, LPARAM(strbuf));
    }
    scaleFactor = (float)DI_MAX / maxForce;
    irsdk_broadcastMsg(
        irsdk_BroadcastFFBCommand, irsdk_FFBCommand_MaxForce, (float)maxForce
    );
    return true;
}

bool Settings::setBumpsFactor(float factor, HWND wnd) {
    if (factor < 0.0f || factor > 100.0f)
        return false;
    //bumpsFactor = pow((float)factor, 2) * BUMPSFORCE_MULTIPLIER;
	bumpsFactor = factor;
    if (wnd != bumpsWnd->trackbar)
        SendMessage(bumpsWnd->trackbar, TBM_SETPOS, TRUE, (int)factor);
    if (wnd != bumpsWnd->value) {
        swprintf_s(strbuf, L"%.1f", factor);
        SendMessage(bumpsWnd->value, WM_SETTEXT, NULL, LPARAM(strbuf));
    }
    return true;
}

bool Settings::setDampingFactor(float factor, HWND wnd) {
    if (factor < 0.0f || factor > 100.0f)
        return false;
    dampingFactor = factor;
    if (wnd != dampingWnd->trackbar)
        SendMessage(dampingWnd->trackbar, TBM_SETPOS, TRUE, (int)factor);
    if (wnd != dampingWnd->value) {
        swprintf_s(strbuf, L"%.1f", factor);
        SendMessage(dampingWnd->value, WM_SETTEXT, NULL, LPARAM(strbuf));
    }
    return true;
}

bool Settings::setSopFactor(float factor, HWND wnd) {
    if (factor < 0.0f || factor > 100.0f)
        return false;
    sopFactor = factor;
    if (wnd != sopWnd->trackbar)
        SendMessage(sopWnd->trackbar, TBM_SETPOS, TRUE, (int)factor);
    if (wnd != sopWnd->value) {
        swprintf_s(strbuf, L"%.1f", factor);
        SendMessage(sopWnd->value, WM_SETTEXT, NULL, LPARAM(strbuf));
    }
    //EnableWindow(sopOffsetWnd->trackbar, factor != 0);
    return true;
}

bool Settings::setSopOffset(float offset, HWND wnd) {
    if (offset < 0.0f || offset > 100.0f)
        return false;
    sopOffset = offset ;
    if (wnd != sopOffsetWnd->trackbar)
        SendMessage(sopOffsetWnd->trackbar, TBM_SETPOS, TRUE, (int)offset);
    if (wnd != sopOffsetWnd->value) {
        swprintf_s(strbuf, L"%.1f", offset);
        SendMessage(sopOffsetWnd->value, WM_SETTEXT, NULL, LPARAM(strbuf));
    }
    return true;
}

bool Settings::setUndersteerFactor(float factor, HWND wnd) {
    if (factor < 0.0f || factor > 100.0f)
        return false;
    understeerFactor = factor;
    if (wnd != understeerWnd->trackbar)
        SendMessage(understeerWnd->trackbar, TBM_SETPOS, TRUE, (int)factor);
    if (wnd != understeerWnd->value) {
        swprintf_s(strbuf, L"%.1f", factor);
        SendMessage(understeerWnd->value, WM_SETTEXT, NULL, LPARAM(strbuf));
    }
    return true;
}

bool Settings::setUndersteerOffset(float offset, HWND wnd) {
    if (offset < 0.0f || offset > 100.0f)
        return false;
    understeerOffset = offset / 250.0f;
    if (wnd != understeerOffsetWnd->trackbar)
        SendMessage(understeerOffsetWnd->trackbar, TBM_SETPOS, TRUE, (int)offset);
    if (wnd != understeerOffsetWnd->value) {
        swprintf_s(strbuf, L"%.1f", offset);
        SendMessage(understeerOffsetWnd->value, WM_SETTEXT, NULL, LPARAM(strbuf));
    }
    return true;
}

bool Settings::setPwMax(float factor, HWND wnd) {
	if (factor < 0.0f || factor > 100.0f)
		return false;
	pwmax = factor;
	if (wnd != PwMaxWnd->trackbar)
		SendMessage(PwMaxWnd->trackbar, TBM_SETPOS, TRUE, (int)factor);
	if (wnd != PwMaxWnd->value) {
		swprintf_s(strbuf, L"%.1f", factor);
		SendMessage(PwMaxWnd->value, WM_SETTEXT, NULL, LPARAM(strbuf));
	}
	return true;
}

bool Settings::setPwMin(float factor, HWND wnd) {
	if (factor < 0.0f || factor > 100.0f)
		return false;
	pwmin = factor;
	if (wnd != PwMinWnd->trackbar)
		SendMessage(PwMinWnd->trackbar, TBM_SETPOS, TRUE, (int)factor);
	if (wnd != PwMinWnd->value) {
		swprintf_s(strbuf, L"%.1f", factor);
		SendMessage(PwMinWnd->value, WM_SETTEXT, NULL, LPARAM(strbuf));
	}
	return true;
}

bool Settings::setPwSpMax(float factor, HWND wnd) {
	if (factor < 1.0f || factor > 300.0f)
		return false;
	pwspmax = factor;
	if (wnd != PwSpMaxWnd->trackbar)
		SendMessage(PwSpMaxWnd->trackbar, TBM_SETPOS, TRUE, (int)factor);
	if (wnd != PwSpMaxWnd->value) {
		swprintf_s(strbuf, L"%.1f", factor);
		SendMessage(PwSpMaxWnd->value, WM_SETTEXT, NULL, LPARAM(strbuf));
	}
	return true;
}

bool Settings::setPwSpMin(float factor, HWND wnd) {
	if (factor < 1.0f || factor > 300.0f)
		return false;
	pwspmin = factor;
	if (wnd != PwSpMinWnd->trackbar)
		SendMessage(PwSpMinWnd->trackbar, TBM_SETPOS, TRUE, (int)factor);
	if (wnd != PwSpMinWnd->value) {
		swprintf_s(strbuf, L"%.1f", factor);
		SendMessage(PwSpMinWnd->value, WM_SETTEXT, NULL, LPARAM(strbuf));
	}
	return true;
}

bool Settings::setspd(float speed) {
	spd = speed;
	return true;
}

bool Settings::setpct(float perc) {
	pct = perc;
	return true;
}

bool Settings::settq(float tor) {
	tq = tor;
	return true;
}

bool Settings::setaccel(float acc) {
	accel = acc;
	return true;
}




bool Settings::setDamp0(float factor, HWND wnd) {
	if (factor < 0.0f || factor > 100.0f)
		return false;
	damp0 = factor;
	if (wnd != Damp0Wnd->trackbar)
		SendMessage(Damp0Wnd->trackbar, TBM_SETPOS, TRUE, (int)factor);
	if (wnd != Damp0Wnd->value) {
		swprintf_s(strbuf, L"%.1f", factor);
		SendMessage(Damp0Wnd->value, WM_SETTEXT, NULL, LPARAM(strbuf));
	}
	return true;
}

bool Settings::setDamp1(float factor, HWND wnd) {
	if (factor < 0.0f || factor > 100.0f)
		return false;
	damp1 = factor;
	if (wnd != Damp1Wnd->trackbar)
		SendMessage(Damp1Wnd->trackbar, TBM_SETPOS, TRUE, (int)factor);
	if (wnd != Damp1Wnd->value) {
		swprintf_s(strbuf, L"%.1f", factor);
		SendMessage(Damp1Wnd->value, WM_SETTEXT, NULL, LPARAM(strbuf));
	}
	return true;
}

bool Settings::setDamp2(float factor, HWND wnd) {
	if (factor < 0.0f || factor > 100.0f)
		return false;
	damp2 = factor;
	if (wnd != Damp2Wnd->trackbar)
		SendMessage(Damp2Wnd->trackbar, TBM_SETPOS, TRUE, (int)factor);
	if (wnd != Damp2Wnd->value) {
		swprintf_s(strbuf, L"%.1f", factor);
		SendMessage(Damp2Wnd->value, WM_SETTEXT, NULL, LPARAM(strbuf));
	}
	return true;
}

bool Settings::setDamp3(float factor, HWND wnd) {
	if (factor < 0.0f || factor > 100.0f)
		return false;
	damp3 = factor;
	if (wnd != Damp3Wnd->trackbar)
		SendMessage(Damp3Wnd->trackbar, TBM_SETPOS, TRUE, (int)factor);
	if (wnd != Damp3Wnd->value) {
		swprintf_s(strbuf, L"%.1f", factor);
		SendMessage(Damp3Wnd->value, WM_SETTEXT, NULL, LPARAM(strbuf));
	}
	return true;
}

bool Settings::setDamp4(float factor, HWND wnd) {
	if (factor < 0.0f || factor > 300.0f)
		return false;
	damp4 = factor;
	if (wnd != Damp4Wnd->trackbar)
		SendMessage(Damp4Wnd->trackbar, TBM_SETPOS, TRUE, factor);
	if (wnd != Damp4Wnd->value) {
		swprintf_s(strbuf, L"%.1f", factor/10);
		SendMessage(Damp4Wnd->value, WM_SETTEXT, NULL, LPARAM(strbuf));
	}
	return true;
}

bool Settings::setDamp5(float factor, HWND wnd) {
	if (factor < 0.0f || factor > 300.0f)
		return false;
	damp5 = factor;
	if (wnd != Damp5Wnd->trackbar)
		SendMessage(Damp5Wnd->trackbar, TBM_SETPOS, TRUE, factor);
	if (wnd != Damp5Wnd->value) {
		swprintf_s(strbuf, L"%.1f", factor/10.0f);
		SendMessage(Damp5Wnd->value, WM_SETTEXT, NULL, LPARAM(strbuf));
	}
	return true;
}

bool Settings::setDamp6(float factor, HWND wnd) {
	if (factor < 0.0f || factor > 100.0f)
		return false;
	damp6 = factor;
	if (wnd != Damp6Wnd->trackbar)
		SendMessage(Damp6Wnd->trackbar, TBM_SETPOS, TRUE, factor);
	if (wnd != Damp6Wnd->value) {
		swprintf_s(strbuf, L"%.1f", factor / 1.0f);
		SendMessage(Damp6Wnd->value, WM_SETTEXT, NULL, LPARAM(strbuf));
	}
	return true;
}


bool Settings::setDamp7(float factor, HWND wnd) {
	if (factor < 0.0f || factor > 100.0f)
		return false;
	damp7 = factor;
	if (wnd != Damp7Wnd->trackbar)
		SendMessage(Damp7Wnd->trackbar, TBM_SETPOS, TRUE, factor);
	if (wnd != Damp7Wnd->value) {
		swprintf_s(strbuf, L"%.1f", factor / 1.0f);
		SendMessage(Damp7Wnd->value, WM_SETTEXT, NULL, LPARAM(strbuf));
	}
	return true;
}


bool Settings::setslr(float factor, HWND wnd) {
	if (factor < 1.0f || factor > 200.0f)
		return false;
	slr = factor;
	if (wnd != slrWnd->trackbar)
		SendMessage(slrWnd->trackbar, TBM_SETPOS, TRUE, (int)factor);
	if (wnd != slrWnd->value) {
		swprintf_s(strbuf, L"%.1f", factor);
		SendMessage(slrWnd->value, WM_SETTEXT, NULL, LPARAM(strbuf));
	}
	return true;
}

bool Settings::setLatForceSat(float factor, HWND wnd) {
	if (factor < 0.0f || factor > 300.0f)
		return false;
	latforcesat = factor;
	if (wnd != LatForceSatWnd->trackbar)
		SendMessage(LatForceSatWnd->trackbar, TBM_SETPOS, TRUE, factor);
	if (wnd != LatForceSatWnd->value) {
		swprintf_s(strbuf, L"%.1f", factor/10);
		SendMessage(LatForceSatWnd->value, WM_SETTEXT, NULL, LPARAM(strbuf));
	}
	return true;
}

bool Settings::setLatForceMax(float factor, HWND wnd) {
	if (factor < 0.0f || factor > 300.0f)
		return false;
	latforcemax = factor;
	if (wnd != LatForceMaxWnd->trackbar)
		SendMessage(LatForceMaxWnd->trackbar, TBM_SETPOS, TRUE, factor);
	if (wnd != LatForceMaxWnd->value) {
		swprintf_s(strbuf, L"%.1f", factor/10);
		SendMessage(LatForceMaxWnd->value, WM_SETTEXT, NULL, LPARAM(strbuf));
	}
	return true;
}

void Settings::setUseLatForce(bool set) {
	uselatforce = set;
	SendMessage(UseLatForceWnd, BM_SETCHECK, set ? BST_CHECKED : BST_UNCHECKED, NULL);
}


void Settings::setUseForceMap(bool set) {
	useforcemap = set;
	SendMessage(UseForceMapWnd, BM_SETCHECK, set ? BST_CHECKED : BST_UNCHECKED, NULL);
}


void Settings::setUse360ForDirect(bool set) {
    use360ForDirect = set;
    SendMessage(use360Wnd, BM_SETCHECK, set ? BST_CHECKED : BST_UNCHECKED, NULL);
}

void Settings::setUseCarSpecific(bool set, char *car) {

    if (!useCarSpecific && set) {
        writeGenericSettings();
        if (car && car[0] != 0)
            readSettingsForCar(car);
        setCarStatus(car);
    }
    else if (useCarSpecific && !set) {
        if (car && car[0] != 0)
            writeSettingsForCar(car);
        readGenericSettings();
        setCarStatus(nullptr);
    }

    useCarSpecific = set;
    SendMessage(carSpecificWnd, BM_SETCHECK, set ? BST_CHECKED : BST_UNCHECKED, NULL);
    writeCarSpecificSetting();

}

void Settings::setReduceWhenParked(bool reduce) { 
    reduceWhenParked = reduce; 
    SendMessage(reduceWhenParkedWnd, BM_SETCHECK, reduce ? BST_CHECKED : BST_UNCHECKED, NULL);
}

void Settings::setRunOnStartup(bool run) { 

    HKEY regKey;
    wchar_t module[MAX_PATH];

    runOnStartup = run;
    SendMessage(runOnStartupWnd, BM_SETCHECK, run ? BST_CHECKED : BST_UNCHECKED, NULL);

    DWORD len = GetModuleFileNameW(NULL, module, MAX_PATH);
    
    if (RegOpenKeyExW(HKEY_CURRENT_USER, RUN_ON_STARTUP_KEY, 0, KEY_ALL_ACCESS, &regKey)) {
        text(L"Failed to open startup registry key");
        return;
    }

    if (run) {
        if (RegSetValueExW(regKey, L"irFFB", 0, REG_SZ, (BYTE *)&module, ++len * sizeof(wchar_t)))
            text(L"Failed to create startup registry value");
    }
    else
        RegDeleteValueW(regKey, L"irFFB");

    RegCloseKey(regKey);

}

void Settings::setStartMinimised(bool minimised) {
    startMinimised = minimised;
    SendMessage(startMinimisedWnd, BM_SETCHECK, minimised ? BST_CHECKED : BST_UNCHECKED, NULL);
}

void Settings::setDebug(bool enabled) {
    debug = enabled;
    SendMessage(debugWnd, BM_SETCHECK, enabled ? BST_CHECKED : BST_UNCHECKED, NULL);
}

float Settings::getBumpsSetting() {
    return sqrt(bumpsFactor / BUMPSFORCE_MULTIPLIER);
}

int Settings::getMinForceSetting() {
    return minForce / MINFORCE_MULTIPLIER;
}

float Settings::getSopOffsetSetting() {
    return sopOffset * 1.0f;
}

float Settings::getUndersteerOffsetSetting() {
    return understeerOffset * 250.0f;
}

void Settings::writeCarSpecificSetting() { 
    HKEY key = getSettingsRegKey();
    if (key == NULL)
        return;
    setRegSetting(key, L"useCarSpecific", useCarSpecific);
    RegCloseKey(key);
}

void Settings::readRegSettings(char *car) {

    wchar_t dguid[GUIDSTRING_MAX];
    DWORD dgsz = sizeof(dguid);
    HKEY key = getSettingsRegKey();

    if (key == NULL) {
        setReduceWhenParked(true);
        setStartMinimised(false);
        setRunOnStartup(false);
        setUseCarSpecific(false, car);
        return;
    }

        
    if (!RegGetValue(key, nullptr, L"device", RRF_RT_REG_SZ, nullptr, dguid, &dgsz))
        if (FAILED(IIDFromString(dguid, &devGuid)))
            devGuid = GUID_NULL;

    setReduceWhenParked(getRegSetting(key, L"reduceWhenParked", true));
    setRunOnStartup(getRegSetting(key, L"runOnStartup", false));
    setStartMinimised(getRegSetting(key, L"startMinimised", false));
    setUseCarSpecific(getRegSetting(key, L"useCarSpecific", false), car);

    RegCloseKey(key);
    
}

void Settings::readGenericSettings() {

    wchar_t dguid[GUIDSTRING_MAX];
    DWORD dgsz = sizeof(dguid);
    HKEY key = getSettingsRegKey();

    if (key == NULL) {
        setFfbType(FFBTYPE_360HZ);
        setMinForce(0, (HWND)-1);
        setMaxForce(45, (HWND)-1);
        setBumpsFactor(0.0f, (HWND)-1);
        setDampingFactor(0.0f, (HWND)-1);
        setSopFactor(0.0f, (HWND)-1);
        setSopOffset(0.0f, (HWND)-1);
        setUndersteerFactor(0.0f, (HWND)-1);
        setUndersteerOffset(0.0f, (HWND)-1);
        setUse360ForDirect(false);
		setPwMin(80.0f, (HWND)-1);
		setPwMax(20.0f, (HWND)-1);
		setPwSpMin(20.0f, (HWND)-1);
		setPwSpMax(120.0f, (HWND)-1);
		setDamp0(0.0f, (HWND)-1);
		setDamp1(0.0f, (HWND)-1);
		setDamp2(0.0f, (HWND)-1);
		setDamp3(0.0f, (HWND)-1);
		setDamp4(100.0f, (HWND)-1);
		setDamp5(100.0f, (HWND)-1);
		setDamp6(0.0f, (HWND)-1);
		setDamp7(0.0f, (HWND)-1);
		setslr(200.0f, (HWND)-1);
		setLatForceSat(1.0f, (HWND)-1);
		setLatForceMax(7.0f, (HWND)-1);
		setUseLatForce(true);
		setUseForceMap(true);

        return;
    }

    setFfbType(getRegSetting(key, L"ffb", FFBTYPE_360HZ));
    setMaxForce(getRegSetting(key, L"maxForce", 45), (HWND)-1);
    setMinForce(getRegSetting(key, L"minForce", 0), (HWND)-1);
    setBumpsFactor(getRegSetting(key, L"bumpsFactor", 0.0f), (HWND)-1);
    setDampingFactor(getRegSetting(key, L"dampingFactor", 0.0f), (HWND)-1);
    setSopFactor(getRegSetting(key, L"yawFactor", 0.0f), (HWND)-1);
    setSopOffset(getRegSetting(key, L"yawOffset", 0.0f), (HWND)-1);
    setUndersteerFactor(getRegSetting(key, L"understeerFactor", 0.0f), (HWND)-1);
    setUndersteerOffset(getRegSetting(key, L"understeerOffset", 0.0f), (HWND)-1);
    setUse360ForDirect(getRegSetting(key, L"use360ForDirect", false));
	setPwMin(getRegSetting(key, L"pwmin", 80.0f), (HWND)-1);
	setPwMax(getRegSetting(key, L"pwmax", 20.0f), (HWND)-1);
	setPwSpMin(getRegSetting(key, L"pwspmin", 80.0f), (HWND)-1);
	setPwSpMax(getRegSetting(key, L"pwspmax", 200.0f), (HWND)-1);
	setDamp0(getRegSetting(key, L"damp0", 0.0f), (HWND)-1);
	setDamp1(getRegSetting(key, L"damp1", 0.0f), (HWND)-1);
	setDamp2(getRegSetting(key, L"damp2", 0.0f), (HWND)-1);
	setDamp3(getRegSetting(key, L"damp3", 0.0f), (HWND)-1);
	setDamp4(getRegSetting(key, L"damp4", 1.0f), (HWND)-1);
	setDamp5(getRegSetting(key, L"damp5", 7.0f), (HWND)-1);
	setDamp6(getRegSetting(key, L"damp6", 0.0f), (HWND)-1);
	setDamp7(getRegSetting(key, L"damp7", 0.0f), (HWND)-1);
	setslr(getRegSetting(key, L"slr", 200.0f), (HWND)-1);
	setLatForceSat(getRegSetting(key, L"latforcesat", 1.0f), (HWND)-1);
	setLatForceMax(getRegSetting(key, L"latforcemax", 7.0f), (HWND)-1);
	setUseLatForce(getRegSetting(key, L"uselatforce", true));
	setUseForceMap(getRegSetting(key, L"useforcemap", true));


    RegCloseKey(key);

}

void Settings::writeRegSettings() {

    wchar_t *guid;
    int len;
    HKEY key = getSettingsRegKey();

    if (key == NULL)
        return;

    if (SUCCEEDED(StringFromCLSID(devGuid, (LPOLESTR *)&guid))) {
        len = (lstrlenW(guid) + 1) * sizeof(wchar_t);
        RegSetValueEx(key, L"device", 0, REG_SZ, (BYTE *)guid, len);
    }
    
    setRegSetting(key, L"reduceWhenParked", getReduceWhenParked());
    setRegSetting(key, L"runOnStartup", getRunOnStartup());
    setRegSetting(key, L"startMinimised", getStartMinimised());

    RegCloseKey(key);

}

void Settings::writeGenericSettings() {

    HKEY key = getSettingsRegKey();

    if (key == NULL)
        return;

    setRegSetting(key, L"ffb", ffbType);
    setRegSetting(key, L"bumpsFactor", getBumpsFactor());
    setRegSetting(key, L"dampingFactor", dampingFactor);
    setRegSetting(key, L"yawFactor", sopFactor);
    setRegSetting(key, L"yawOffset", getSopOffsetSetting());
    setRegSetting(key, L"maxForce", maxForce);
    setRegSetting(key, L"minForce", getMinForceSetting());
    setRegSetting(key, L"use360ForDirect", use360ForDirect);
	setRegSetting(key, L"understeerFactor", getUndersteerFactor());
	setRegSetting(key, L"pwmin", pwmin);
	setRegSetting(key, L"pwmax", pwmax);
	setRegSetting(key, L"pwspmin", pwspmin);
	setRegSetting(key, L"pwspmax", pwspmax);
	setRegSetting(key, L"damp0", damp0);
	setRegSetting(key, L"damp1", damp1);
	setRegSetting(key, L"damp2", damp2);
	setRegSetting(key, L"damp3", damp3);
	setRegSetting(key, L"damp4", damp4);
	setRegSetting(key, L"damp5", damp5);
	setRegSetting(key, L"damp6", damp6);
	setRegSetting(key, L"damp7", damp7);
	setRegSetting(key, L"slr", slr);
	setRegSetting(key, L"latforcesat", latforcesat);
	setRegSetting(key, L"latforcemax", latforcemax);
	setRegSetting(key, L"uselatforce", uselatforce);
	setRegSetting(key, L"useforcemap", useforcemap);

	
    RegCloseKey(key);

}

void Settings::readSettingsForCar(char *car) {

    PWSTR path = getIniPath();

    if (path == nullptr) {
        text(L"Failed to locate documents folder, can't read ini");
        return;
    }

    std::ifstream iniFile(path);
    std::string line;

    char carName[MAX_CAR_NAME];
	int type = 2, min = 0, max = 45, longLoad = 1, use360 = 0, uselatforce = 1, useforcemap=1;
    float bumps = 0.0f, damping = 0.0f, yaw = 0.0f, yawOffset = 0.0f;
	float understeer = 0.0f, understeerOffset = 0.0f, pwmin = 0.0f, pwmax = 0.0;
	float pwspmin=0.0f, pwspmax=0.0f, damp0=0.0f, damp1=0.0f, damp2 = 0.0f, damp3 = 0.0f, damp4 = 0.0f, damp5 = 0.0f, damp6 = 0.0f, damp7 = 0.0f, slr=0.0f, latforcesat=0.0f, latforcemax=0.0f;
	

    memset(carName, 0, sizeof(carName));

    while (std::getline(iniFile, line)) {
        if (
            sscanf_s(
                line.c_str(), INI_SCAN_FORMAT,
                carName, sizeof(carName),
                &type, &min, &max, &bumps, &damping, &longLoad, &use360, &yaw,
                &yawOffset, &understeer, &understeerOffset, &pwmin, &pwmax, 
				&pwspmin , &pwspmax, &damp0 , &damp1 , &damp2 , &damp3 , &damp4 , &damp5 , &damp6, &damp7, &slr,
				&latforcesat, &latforcemax, &uselatforce, &useforcemap
				
            ) < 8
        )
            continue;
        if (strcmp(carName, car) == 0)
            break;
    }

    if (strcmp(carName, car) != 0)
        goto DONE;

    text(L"Loading settings for car %s", car);
	//text(L"forcemap %f", latforcemax);
    setFfbType(type);
    setMinForce(min, (HWND)-1);
    setMaxForce(max, (HWND)-1);
    setBumpsFactor(bumps, (HWND)-1);
    setDampingFactor(damping, (HWND)-1);
    setSopFactor(yaw, (HWND)-1);
    setSopOffset(yawOffset, (HWND)-1);
    setUndersteerFactor(understeer, (HWND)-1);
    setUndersteerOffset(understeerOffset, (HWND)-1);
    setUse360ForDirect(use360 > 0);
	setPwMin(pwmin, (HWND)-1);
	setPwMax(pwmax, (HWND)-1);
	setPwSpMin(pwspmin, (HWND)-1);
	setPwSpMax(pwspmax, (HWND)-1);
	setDamp0(damp0,(HWND) - 1);
	setDamp1(damp1,(HWND) - 1);
	setDamp2(damp2, (HWND)-1);
	setDamp3(damp3, (HWND)-1);
	setDamp4(damp4, (HWND)-1);
	setDamp5(damp5, (HWND)-1);
	setDamp6(damp6, (HWND)-1);
	setDamp7(damp7, (HWND)-1);
	setslr(slr, (HWND)-1);
	setLatForceSat(latforcesat, (HWND)-1);
	setLatForceMax(latforcemax, (HWND)-1);
	setUseForceMap(useforcemap > 0);
	setUseLatForce(uselatforce > 0);

	



DONE:
    iniFile.close();
    delete[] path;

}

void Settings::writeSettingsForCar(char *car) {

    PWSTR path = getIniPath();

    if (path == nullptr) {
        text(L"Failed to locate documents folder, can't write ini");
        return;
    }

    PWSTR tmpPath = new wchar_t[lstrlen(path) + 5];
    lstrcpy(tmpPath, path);
    lstrcat(tmpPath, L".tmp");

    std::ifstream iniFile(path);
    std::ofstream tmpFile(tmpPath);
    std::string line;

    char carName[MAX_CAR_NAME], buf[256];
	int type = 1, min = 0, max = 45, longLoad = 0, use360 = 0, uselatforce=0, useforcemap=0, uselatforcet = 0, useforcemapt = 0;
	float bumps = 0.0f, damping = 0.0f, yaw = 0.0f, yawOffset = 0.0f;
	float understeer = 0.0f, understeerOffset = 0.0f, pwmin = 0.0f, pwmax = 0.0;
	float pwspmin = 0.0f, pwspmax = 0.0f, damp0 = 0.0f, damp1 = 0.0f, damp2 = 0.0f, damp3 = 0.0f, damp4 = 0.0f, damp5 = 0.0f, damp6 = 0.0f, damp7 = 0.0f, slr = 0.0f, latforcesat=0.0f, latforcemax=0.0f;
    bool written = false, iniPresent = iniFile.good();
	if (getUseLatForce())
		uselatforce = 1;
	if (getUseForceMap())
		useforcemap = 1;
	
    text(L"Writing settings for car %s", car);
	//text(L"powersteer %i", useforcemap);
    memset(carName, 0, sizeof(carName));

    while (std::getline(iniFile, line)) {

        if (line.length() > 255)
            continue;
        if (
            sscanf_s(
                line.c_str(), INI_SCAN_FORMAT,
                carName, sizeof(carName),
				&type, &min, &max, &bumps, &damping, &longLoad, &use360, &yaw,
				&yawOffset, &understeer, &understeerOffset, &pwmin, &pwmax,
				&pwspmin, &pwspmax, &damp0, &damp1, &damp2, &damp3, &damp4, &damp5, &damp6, &damp7, &slr,
				&latforcesat, &latforcemax, &uselatforcet, &useforcemapt
				
            ) < 8
        ) {
            strcpy_s(buf, line.c_str());
            writeWithNewline(tmpFile, buf);
            continue;
        }
        if (strcmp(carName, car) != 0) {
            strcpy_s(buf, line.c_str());
            writeWithNewline(tmpFile, buf);
			//text(L"powersteer %i", useforcemap);
            continue;
        }
        sprintf_s(
            buf, INI_PRINT_FORMAT,
            car, ffbType, getMinForceSetting(), maxForce, getBumpsFactor(),
            dampingFactor, 1, use360ForDirect, sopFactor, getSopOffsetSetting(),
            understeerFactor, getUndersteerOffsetSetting(), 
			getPwMin(), getPwMax(), getPwSpMin(), getPwSpMax(),
			getDamp0(), getDamp1(), getDamp2(), getDamp3(), getDamp4(), getDamp5(), getDamp6(), getDamp7(), getslr(), getLatForceSat(), getLatForceMax(), uselatforce, useforcemap
        );
        writeWithNewline(tmpFile, buf);
        written = true;
    }
	//text(L"powersteer %i", useforcemap);
    if (written)
        goto MOVE;

    if (!iniPresent) {
        sprintf_s(buf, "car:ffbType:minForce:maxForce:bumps:damping:notUsed:effUse360:sop:sopOffset:understeer:understeerOffset\r\n\r\n");
        tmpFile.write(buf, strlen(buf));
        sprintf_s(buf, "ffbType          | 0 = 360, 1 = 360I, 2 = 60DF_360, 3 = 60DF_720\r\n");
        tmpFile.write(buf, strlen(buf));
        sprintf_s(buf, "minForce         | min = 0, max = 20\r\n");
        tmpFile.write(buf, strlen(buf));
        sprintf_s(buf, "maxForce         | min = %d, max = %d\r\n", MIN_MAXFORCE, MAX_MAXFORCE);
        tmpFile.write(buf, strlen(buf));
        sprintf_s(buf, "bumps            | min = 0, max = 100\r\n");
        tmpFile.write(buf, strlen(buf));
        sprintf_s(buf, "damping          | min = 0, max = 100\r\n");
        tmpFile.write(buf, strlen(buf));
        sprintf_s(buf, "notUsed          | N/A\r\n");
        tmpFile.write(buf, strlen(buf));
        sprintf_s(buf, "effUse360        | off = 0, on = 1\r\n");
        tmpFile.write(buf, strlen(buf));
        sprintf_s(buf, "sop              | min = 0, max = 100\r\n\r\n");
        tmpFile.write(buf, strlen(buf));
        sprintf_s(buf, "sopOffset        | min = 0, max = 100\r\n\r\n");
        tmpFile.write(buf, strlen(buf));
        sprintf_s(buf, "understeer       | min = 0, max = 100\r\n\r\n");
        tmpFile.write(buf, strlen(buf));
        sprintf_s(buf, "understeerOffset | min = 0, max = 100\r\n\r\n");
        tmpFile.write(buf, strlen(buf));
    }

    sprintf_s(
        buf, INI_PRINT_FORMAT,
		car, ffbType, getMinForceSetting(), maxForce, getBumpsFactor(),
		dampingFactor, 1, use360ForDirect, sopFactor, getSopOffsetSetting(),
		understeerFactor, getUndersteerOffsetSetting(), getPwMin(), getPwMax(), getPwSpMin(), getPwSpMax(),
		getDamp0(), getDamp1(), getDamp2(), getDamp3(), getDamp4(), getDamp5(), getDamp6(), getDamp7(), getslr(), getLatForceSat(), getLatForceMax(),uselatforce, useforcemap
    );
    writeWithNewline(tmpFile, buf);

MOVE:
    iniFile.close();
    tmpFile.close();

    if (!MoveFileEx(tmpPath, path, MOVEFILE_REPLACE_EXISTING))
        text(L"Failed to update ini file, error %d", GetLastError());

    delete[] path;
    delete[] tmpPath;
	
}

wchar_t *Settings::ffbTypeString(int type) {
    switch (type) {
        case FFBTYPE_360HZ:             return L"Telemetry based";
        //case FFBTYPE_360HZ_INTERP:      return L"360 Hz interpolated";
        case FFBTYPE_DIRECT_FILTER:     return L"Direct";
        //case FFBTYPE_DIRECT_FILTER_720: return L"60 Hz direct filtered 720";
        default:                        return L"Unknown FFB type";
    }
}

PWSTR Settings::getIniPath() {

    PWSTR docsPath;
    wchar_t *path;

    if (SHGetKnownFolderPath(FOLDERID_Documents, 0, NULL, &docsPath) != S_OK)
        return nullptr;

    path = new wchar_t[lstrlen(docsPath) + lstrlen(INI_PATH) + 1];

    lstrcpyW(path, docsPath);
    lstrcatW(path, INI_PATH);
    CoTaskMemFree(docsPath);

    return path;

}

PWSTR Settings::getLogPath() {

    PWSTR docsPath;
    wchar_t buf[64];
    wchar_t *path;
    SYSTEMTIME lt;

    if (SHGetKnownFolderPath(FOLDERID_Documents, 0, NULL, &docsPath) != S_OK)
        return nullptr;

    GetLocalTime(&lt);
    
    lstrcpyW(buf, L"\\irFFB-");
    int len = wcslen(buf) * sizeof(wchar_t);
    StringCbPrintf(
        buf + wcslen(buf), sizeof(buf) - len, L"%d-%02d-%02d-%02d-%02d-%02d.log",
        lt.wYear, lt.wMonth, lt.wDay, lt.wHour, lt.wMinute, lt.wSecond
    );

    path = new wchar_t[lstrlen(docsPath) + lstrlen(buf) + 1];

    lstrcpyW(path, docsPath);
    lstrcatW(path, buf);
    CoTaskMemFree(docsPath);

    return path;

}

void Settings::writeWithNewline(std::ofstream &file, char *buf) {
    int len = strlen(buf);
    buf[len] = '\n';
    file.write(buf, len + 1);
}