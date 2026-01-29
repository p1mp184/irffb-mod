#pragma once
#include "stdafx.h"
#include "irFFB.h"

class Settings {

    public:

        static HKEY getSettingsRegKey();
        static LSTATUS setRegSetting(HKEY, wchar_t *, int);
        static LSTATUS setRegSetting(HKEY, wchar_t *, float);
        static LSTATUS setRegSetting(HKEY, wchar_t *, bool);
        static int getRegSetting(HKEY, wchar_t *, int);
        static float getRegSetting(HKEY, wchar_t *, float);
        static bool getRegSetting(HKEY, wchar_t *, bool);

        Settings();
        void setDevWnd(HWND);
        HWND getDevWnd() { return devWnd; };
        void setFfbWnd(HWND);
        HWND getFfbWnd() { return ffbWnd; };
        void setMinWnd(sWins_t *);
        sWins_t *getMinWnd() { return minWnd; };
        void setMaxWnd(sWins_t *);
        sWins_t *getMaxWnd() { return maxWnd; };
        void setBumpsWnd(sWins_t *);
        sWins_t *getBumpsWnd() { return bumpsWnd; };
        void setDampingWnd(sWins_t *);
        sWins_t *getDampingWnd() { return dampingWnd; };
        void setSopWnd(sWins_t *);
        sWins_t *getSopWnd() { return sopWnd; };
        void setSopOffsetWnd(sWins_t *);
        sWins_t *getSopOffsetWnd() { return sopOffsetWnd; };
        void setUndersteerWnd(sWins_t *);
        sWins_t *getUndersteerWnd() { return understeerWnd; };
        void setUndersteerOffsetWnd(sWins_t *);
        sWins_t *getUndersteerOffsetWnd() { return understeerOffsetWnd; };
        void setUse360Wnd(HWND);
        HWND getUse360Wnd() { return use360Wnd; };
		void setPwMinWnd(sWins_t*);
		sWins_t* getPwMinWnd() {
			return PwMinWnd;
		};
		void setPwMaxWnd(sWins_t*);
		sWins_t* getPwMaxWnd() {
			return PwMaxWnd;
		};
		void setPwSpMinWnd(sWins_t*);
		sWins_t* getPwSpMinWnd() {
			return PwSpMinWnd;
		};
		void setPwSpMaxWnd(sWins_t*);
		sWins_t* getPwSpMaxWnd() {
			return PwSpMaxWnd;
		};


		void setDamp0Wnd(sWins_t*);
		sWins_t* getDamp0Wnd() {
			return Damp0Wnd;
		};
		void setDamp1Wnd(sWins_t*);
		sWins_t* getDamp1Wnd() {
			return Damp1Wnd;
		};
		void setDamp2Wnd(sWins_t*);
		sWins_t* getDamp2Wnd() {
			return Damp2Wnd;
		};
		void setDamp3Wnd(sWins_t*);
		sWins_t* getDamp3Wnd() {
			return Damp3Wnd;
		};
		void setDamp4Wnd(sWins_t*);
		sWins_t* getDamp4Wnd() {
			return Damp4Wnd;
		};
		void setDamp5Wnd(sWins_t*);
		sWins_t* getDamp5Wnd() {
			return Damp5Wnd;
		};
		void setDamp6Wnd(sWins_t*);
		sWins_t* getDamp6Wnd() {
			return Damp6Wnd;
		};
		void setDamp7Wnd(sWins_t*);
		sWins_t* getDamp7Wnd() {
			return Damp7Wnd;
		};
		void setslrWnd(sWins_t*);
		sWins_t* getslrWnd() {
			return slrWnd;
		};

		void setLatForceSatWnd(sWins_t*);
		sWins_t* getLatForceSatWnd() {
			return LatForceSatWnd;
		};

		void setLatForceMaxWnd(sWins_t*);
		sWins_t* getLatForceMaxWnd() {
			return LatForceMaxWnd;
		};

		void setUseLatForceWnd(HWND);
		HWND getUseLatForceWnd() { return UseLatForceWnd; };


		void setUseForceMapWnd(HWND);
		HWND getUseForceMapWnd() { return UseForceMapWnd; };


        void setCarSpecificWnd(HWND);
        HWND getCarSpecificWnd() { return carSpecificWnd; };
        void setReduceWhenParkedWnd(HWND);
        HWND getReduceWhenParkedWnd() { return reduceWhenParkedWnd; };
        void setRunOnStartupWnd(HWND);
        HWND getRunOnStartupWnd() { return runOnStartupWnd; };
        void setStartMinimisedWnd(HWND);
        HWND getStartMinimisedWnd() { return startMinimisedWnd; };
        void setDebugWnd(HWND);
        HWND getDebugWnd() { return debugWnd; };

        void clearFfbDevices();
        void addFfbDevice(GUID dev, const wchar_t *);
        void setFfbDevice(int);
        bool isFfbDevicePresent();
        GUID getFfbDevice() { return devGuid; };
        void setFfbType(int);
        int getFfbType() { return ffbType; };
        bool setMinForce(int, HWND);
        int getMinForce() { return minForce; };
        bool setMaxForce(int, HWND);
        int getMaxForce() { return maxForce; };
        float getScaleFactor() { return scaleFactor; };
        bool setBumpsFactor(float, HWND);
        float getBumpsFactor() { return bumpsFactor; };
        bool setDampingFactor(float, HWND);
        float getDampingFactor() { return dampingFactor; };
        bool setSopFactor(float, HWND);
        float getSopFactor() { return sopFactor; };
        bool setSopOffset(float, HWND);
        float getSopOffset() { return sopOffset; };
        bool setUndersteerFactor(float, HWND);
        float getUndersteerFactor() { return understeerFactor; };
        bool setUndersteerOffset(float, HWND);
        float getUndersteerOffset() { return understeerOffset; };

		bool setPwMax(float, HWND);
		float getPwMax() { return pwmax; };
		bool setPwMin(float, HWND);
		float getPwMin() { return pwmin; };
		bool setPwSpMax(float, HWND);
		float getPwSpMax() { return pwspmax; };
		bool setPwSpMin(float, HWND);
		float getPwSpMin() { return pwspmin; };

		bool setspd(float);
		float getspd() { return spd; };

		bool setpct(float);
		float getpct() { return pct; };

		bool settq(float);
		float gettq() { return tq; };

		bool setaccel(float);
		float getaccel() { return accel; };




		bool setDamp0(float, HWND);
		float getDamp0() { return damp0; };
		bool setDamp1(float, HWND);
		float getDamp1() { return damp1; };
		bool setDamp2(float, HWND);
		float getDamp2() { return damp2; };
		bool setDamp3(float, HWND);
		float getDamp3() { return damp3; };
		bool setDamp4(float, HWND);
		float getDamp4() { return damp4; };
		bool setDamp5(float, HWND);
		float getDamp5() { return damp5; };
		bool setDamp6(float, HWND);
		float getDamp6() { return damp6; };
		bool setDamp7(float, HWND);
		float getDamp7() { return damp7; };
		bool setslr(float, HWND);
		float getslr() { return slr; };

		bool setLatForceSat(float, HWND);
		float getLatForceSat() { return latforcesat; };
		bool setLatForceMax(float, HWND);
		float getLatForceMax() { return latforcemax; };

		void setUseLatForce(bool);
		bool getUseLatForce() { return uselatforce; };


		void setUseForceMap(bool);
		bool getUseForceMap() { return useforcemap; };

        void setUse360ForDirect(bool);
        bool getUse360ForDirect() { return use360ForDirect; };
        void setUseCarSpecific(bool, char *);
        bool getUseCarSpecific() { return useCarSpecific; };
        void setReduceWhenParked(bool);
        bool getReduceWhenParked() { return reduceWhenParked; };
        void setRunOnStartup(bool);
        bool getRunOnStartup() { return runOnStartup; };
        void setStartMinimised(bool);
        bool getStartMinimised() { return startMinimised; };
        void setDebug(bool);
        bool getDebug() { return debug; };
        float getBumpsSetting();
        int getMinForceSetting();
        float getSopOffsetSetting();
        float getUndersteerOffsetSetting();
        void writeCarSpecificSetting();
        void readRegSettings(char *);
        void readGenericSettings();
        void writeRegSettings();
        void writeGenericSettings();
        void readSettingsForCar(char *);
        void writeSettingsForCar(char *);
        PWSTR getLogPath();

	private:
		HWND devWnd, ffbWnd;
		sWins_t* minWnd, * maxWnd, * bumpsWnd, * dampingWnd, * sopWnd, * sopOffsetWnd, * understeerWnd, * understeerOffsetWnd, * PwMaxWnd, * PwMinWnd, * PwSpMaxWnd, * PwSpMinWnd, * Damp0Wnd, * Damp1Wnd, * Damp2Wnd, * Damp3Wnd, * Damp4Wnd, * Damp5Wnd, * Damp6Wnd, * Damp7Wnd, * slrWnd, * LatForceMaxWnd, * LatForceSatWnd;
		HWND use360Wnd, carSpecificWnd, reduceWhenParkedWnd, UseForceMapWnd, UseLatForceWnd;
		HWND runOnStartupWnd, startMinimisedWnd, debugWnd;
		int ffbType, ffdeviceIdx, minForce, maxForce;
		float scaleFactor, bumpsFactor, dampingFactor, sopFactor, sopOffset, understeerFactor, understeerOffset, pwmin, pwmax, pwspmin, pwspmax, damp0, damp1, damp2, damp3, damp4, damp5, damp6, damp7, slr, spd, tq, accel, pct, latforcesat, latforcemax;
		bool use360ForDirect, useCarSpecific, debug, useforcemap, uselatforce;
		bool reduceWhenParked, runOnStartup, startMinimised;
		GUID devGuid = GUID_NULL, ffdevices[MAX_FFB_DEVICES];
		wchar_t strbuf[64];
		HANDLE debugHnd;

		wchar_t* ffbTypeString(int);
		PWSTR getIniPath();
		void writeWithNewline(std::ofstream&, char*);

};