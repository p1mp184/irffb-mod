/*

senza broadcast il pct tiene smoothing ma non forcemap.
con broadcast non tiene nulla.

Copyright (c) 2016 NLP

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

#include "irFFB.h"
#include "Settings.h"
#include "jetseat.h"
#include "fan.h"
#include "hidguardian.h"
#include "public.h"
#include "yaml_parser.h"
#include "vjoyinterface.h"
#include <time.h>
#include <bits.h>
#include <Windows.h>
#include <iostream>
#include <ctime>
#include <ratio>
#include <chrono>
#include "stdafx.h"
#using <System.dll>

using namespace System;
using namespace System::IO;
using namespace System::Net;
using namespace System::Text::RegularExpressions;

#define MAX_LOADSTRING 100

#define STATUS_CONNECTED_PART 0
#define STATUS_ONTRACK_PART 1
#define STATUS_CAR_PART 2

extern HANDLE hDataValidEvent;

// Globals
HINSTANCE hInst;
WCHAR szTitle[MAX_LOADSTRING];
WCHAR szWindowClass[MAX_LOADSTRING];
NOTIFYICONDATA niData;

HANDLE globalMutex;

HANDLE debugHnd = INVALID_HANDLE_VALUE;
wchar_t debugLastMsg[512];
LONG debugRepeat = 0;

LPDIRECTINPUT8 pDI = nullptr;
LPDIRECTINPUTDEVICE8 ffdevice = nullptr;
LPDIRECTINPUTEFFECT effect = nullptr;
LPDIRECTINPUTEFFECT effectdamp = nullptr;
LPDIRECTINPUTEFFECT effectfri = nullptr;

CRITICAL_SECTION effectCrit;
CRITICAL_SECTION effectdCrit;
CRITICAL_SECTION effectfCrit;

DIJOYSTATE joyState;
DWORD axes[1] = { DIJOFS_X };
LONG  dir[1] = { 0 };
DIPERIODIC pforce;
DIEFFECT   dieff;
DIEFFECT dieffdamp;
DICONDITION   didamp;

DIEFFECT diefffri;
DICONDITION   difri;

LogiLedData logiLedData;
DIEFFESCAPE logiEscape;

Settings settings;
//Settings settings;
JetSeat* jetseat;
Fan* fan;
HidGuardian* hidGuardian;

float firc6[] = {
	0.1295867f, 0.2311436f, 0.2582509f, 0.1923936f, 0.1156718f, 0.0729534f
};
float firc12[] = {
	0.0322661f, 0.0696877f, 0.0967984f, 0.1243019f, 0.1317534f, 0.1388793f,
	0.1129315f, 0.0844297f, 0.0699100f, 0.0567884f, 0.0430215f, 0.0392321f
};

char car[MAX_CAR_NAME];
understeerCoefs usteerCoefs[] = {
	{ "audir8gt3",          52.0f, 78.0f  },
	{ "ferrari488gt3",      46.0f, 54.0f  },
	{ "ferrari488gte",      44.0f, 46.0f  },
	{ "formularenault20",   34.5f, 96.0f  },
	{ "lotus79",            27.8f, 104.0f },
	{ "mercedesamggt3",     37.5f, 82.0f  },
	{ "mx5 mx52016",        36.0f, 96.0f  },
	{ "porsche911cup",      46.0f, 88.0f  },
	{ "porsche991rsr",      42.0f, 72.0f  },
	{ "rt2000",             25.0f, 86.0f  }
};
float damp[] = { 1.81069958847737f, 1.53086419753086f, 1.18518518518519f, 1.11111111111111f, 0.666666666666667f,1 };

float divider = 0.0f;

float forcemax = 100.0f;

float tq[] = { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f };
float lat[] = { 0.0f,0.0f,0.0f,0.0f,0.0f,0.0f };
float tr[60] = {};
int trc = 0;
float pwmin = 70;
float pwmax = 32;
float pwspmin = 20;
float pwspmax = 150;
float slr = 100.0f;
clock_t sta = 0, end = 0, sta1 = 0, sta2 = 0, sta3 = 0;


float temp = 0.0f;

int force = 0;
volatile float suspForce = 0.0f;
volatile float yawForce[DIRECT_INTERP_SAMPLES];
__declspec(align(16)) volatile float suspForceST[DIRECT_INTERP_SAMPLES];
bool onTrack = false, stopped = true, deviceChangePending = false, logiWheel = false;

volatile int ffbMag = 0;
volatile bool nearStops = false;

int numButtons = 0, numPov = 0, vjButtons = 0, vjPov = 0;
UINT samples, clippedSamples;

HANDLE wheelEvent = CreateEvent(nullptr, false, false, L"WheelEvent");
HANDLE ffbEvent = CreateEvent(nullptr, false, false, L"FFBEvent");

HWND mainWnd, textWnd, statusWnd;

LARGE_INTEGER freq;

int vjDev = 1;
FFB_DATA ffbPacket;

float* floatvarptr(const char* data, const char* name) {
	int idx = irsdk_varNameToIndex(name);
	if (idx >= 0)
		return (float*)(data + irsdk_getVarHeaderEntry(idx)->offset);
	else
		return nullptr;
}

int* intvarptr(const char* data, const char* name) {
	int idx = irsdk_varNameToIndex(name);
	if (idx >= 0)
		return (int*)(data + irsdk_getVarHeaderEntry(idx)->offset);
	else
		return nullptr;
}

bool* boolvarptr(const char* data, const char* name) {
	int idx = irsdk_varNameToIndex(name);
	if (idx >= 0)
		return (bool*)(data + irsdk_getVarHeaderEntry(idx)->offset);
	else
		return nullptr;
}

// Thread that reads the wheel, writes to vJoy and updates the DI effect
DWORD WINAPI readWheelThread(LPVOID lParam) {

	UNREFERENCED_PARAMETER(lParam);

	HRESULT res;
	JOYSTICK_POSITION vjData;
	DWORD* hats[] = { &vjData.bHats, &vjData.bHatsEx1, &vjData.bHatsEx2, &vjData.bHatsEx3 };
	ResetVJD(vjDev);
	LONG lastX;
	LARGE_INTEGER lastTime, time, elapsed;
	float vel[DIRECT_INTERP_SAMPLES] = { 0.0f }, fd[4] = { 0.0f };
	float acca[200] = { 0.0f };
	float accb[200] = { 0.0f };
	int velIdx = 0, vi = 0, fdIdx = 0;
	float d = 0.0f;
	int numHandles = 0, dataLen = 0, lastGear = 0;
	lastTime.QuadPart = 0;
	float spd = 0.0f;
	float tq = 0.0f;
		int STnumSamples = 0, STmaxIdx = 0, lastTrackSurface = -1;


	float pct = 0.0f;
	float spmin = 0.0f;
	float spmax = 0.0f;
	float dmin = 0.0f;
	float dmax = 0.0f;
	float df = 0.0f;
	float frmin = 0.0f;
	float frmax = 0.0f;
	float fr = 0.0f;
	float imin = 0.0f;
	float imax = 0.0f;
	float ddmin = 0.0f;
	float ddsmin = 0.0f;
	float ddmax = 0.0f;
	float ddsmax = 0.0f;
	float dd = 0.0f;
	float dds = 0.0f;
	float in = 0.0f;
	float accel[50] = {};
	float accela = 0.0f;
	float acc = 0.0f;
	float acc2 = 0.0f;
	float vela[2] = {};
	float mytq[50] = {};
	float mytqa = 0.0f;
	int ct = 0;
	int ca = 0;
	float aa = 30.0f;
	int cb = 0;
	float ab = 4.0f;
	int cc = 0;
	float ac = 4.0f;




	while (true) {
		mytqa = 0.0f;
		accela = 0.0f;
		DWORD signaled = WaitForSingleObject(wheelEvent, 1);

		if (!ffdevice)
			continue;

		if (signaled == WAIT_OBJECT_0) {

			res = ffdevice->GetDeviceState(sizeof(joyState), &joyState);
			if (res != DI_OK) {
				text(L"GetDeviceState returned: 0x%x, requesting reacquire", res);
				reacquireDIDevice();
				continue;
			}

			vjData.wAxisX = joyState.lX;
			vjData.wAxisY = joyState.lY;
			vjData.wAxisZ = joyState.lZ;
			vjData.wAxisXRot = joyState.lRx;
			vjData.wAxisYRot = joyState.lRy;
			vjData.wAxisZRot = joyState.lRz;

			if (vjButtons > 0)
				for (int i = 0; i < numButtons; i++) {
					if (joyState.rgbButtons[i])
						vjData.lButtons |= 1 << i;
					else
						vjData.lButtons &= ~(1 << i);
				}

			// This could be wrong, untested..
			if (vjPov > 0)
				for (int i = 0; i < numPov && i < 4; i++)
					* hats[i] = joyState.rgdwPOV[i];

			UpdateVJD(vjDev, (PVOID)& vjData);

			if (effect == nullptr)
				continue;

	//		if (settings.getDampingFactor() != 0.0f || nearStops) {

				QueryPerformanceCounter(&time);

				if (lastTime.QuadPart != 0) {
					elapsed.QuadPart = (time.QuadPart - lastTime.QuadPart) * 1000000;
					elapsed.QuadPart /= freq.QuadPart;
					vel[velIdx] = (float)(joyState.lX - lastX) / elapsed.QuadPart;

					vela[1] = vela[0];
					vela[0] = vel[velIdx];//vel sono punti al secondo max 65000
					accela = 1000000 * 1000000 * 0.00028993f * (vela[0] - vela[1]) / elapsed.QuadPart; //rad/s, valido per 1080 gradi


					//if(abs(accela)>1)
					//text(L"acc %f", mytqa);


				}


				
				


				acca[ca] = accela;
				ca = ca + 1;
				if (ca == aa)
					ca = 0;
				accela = 0.0f;
				for (int i = 0; i < aa; i++)
					accela = accela + acca[i];
				accela = accela / aa;

				acc = 0.0f;
				accel[cb] = accela; 
				cb = cb + 1;
				if (cb == ab)
					cb = 0;
				for (int i = 0; i < ab; i++)
					acc = acc + accel[i];
				acc = acc / ab;

				acc2 = 0.0f;
				accb[cc] = acc;
				cc = cc + 1;
				if (cc == ac)
					cc = 0;
				for (int i = 0; i < ac; i++)
					acc2 = acc2 + accb[i];
				acc2 = acc2 / ac;


				lastTime.QuadPart = time.QuadPart;
				lastX = joyState.lX;

				vi = velIdx;

				if (++velIdx > DIRECT_INTERP_SAMPLES - 1)
					velIdx = 0;

				fd[fdIdx] = vel[vi++] * firc6[0];
				for (int i = 1; i < DIRECT_INTERP_SAMPLES; i++) {
					if (vi > DIRECT_INTERP_SAMPLES - 1)
						vi = 0;
					fd[fdIdx] += vel[vi++] * firc6[i];
				}

				if (++fdIdx > 3)
					fdIdx = 0;

				d = (fd[0] + fd[1] + fd[2] + fd[3]) / 4.0f;

				spmax = settings.getPwSpMax() / 3.6;
				spmin = settings.getPwSpMin() / 3.6;

				spd = settings.getspd();
				dmax = settings.getDampingFactor();
				dmin = settings.getDamp1();
				frmin = settings.getDamp3();
				frmax = settings.getDamp2();
				imin = settings.getSopFactor();
				imax = settings.getBumpsFactor();
				ddmin = settings.getMinForce();
				ddmax = settings.getDamp6()*100.0f;
				ddsmin = settings.getSopOffset();
				ddsmax = settings.getDamp7();


				if (spd < spmin)
				{
					df = dmin;
					fr = frmin;
					in = imin;
					dd = ddmin;
					dds = ddsmin;

				}

				if (spd >= spmin && spd < spmax)
				{
					df = dmin + (spd - pwspmin) * (dmax - dmin) / (spmax - spmin);
					fr = frmin + (spd - pwspmin) * (frmax - frmin) / (spmax - spmin);
					in = imin + (spd - pwspmin) * (imax - imin) / (spmax - spmin);
					dd = ddmin + (spd - pwspmin) * (ddmax - ddmin) / (spmax - spmin);
					dds = ddsmin + (spd - pwspmin) * (ddsmax - ddsmin) / (spmax - spmin);
				}

				if (spd >= spmax)
				{
					df = dmax;
					fr = frmax;
					in = imax;
					dd = ddmax;
					dds = ddsmax;
				}


				if(abs(ffbMag) <= dds / 100 * DI_MAX)
				df = df + dd /100.0f * (1 - abs(ffbMag) / ((dds +0.1f) / 100 * DI_MAX));
				
				//text(L"dd %.1f dds %.1f df %.1f ",dd/100.0f,dds, df);
				
				//d = d * (*speed / 300);

				//df = (float)(dmin + 3.0f * abs(ffbMag) / float(IR_MAX) * (dmax - dmin));
				//fr = (float)(frmin + 3.0f * abs(ffbMag) / float(IR_MAX) * (frmax - frmin));
				//text(L"mag %f  df %.1f ", (float)(1.0f*abs(ffbMag/float(IR_MAX))*100.0f ), df);
				//if (ffbMag > 0)
					//ffbMag = 1.45f*ffbMag;  //int(pow(float(abs(ffbMag) / float(IR_MAX)), 1.0f + settings.getMinForce() / 10000.0f * 3.0f)*float(IR_MAX));
				//if (ffbMag < 0)
				//	ffbMag = (int)(ffbMag * 0.3546879f);//int(-pow(float(abs(ffbMag) / float(IR_MAX)), 1.0f + settings.getMinForce() / 10000.0f * 3.0f) * float(IR_MAX));
				//text(L"mag1 %f    ", int(ffbMag* 1.24367f));
				if (fr == 0.0f)
					fr = 0.1f;

				if (nearStops)
					d *= DAMPING_MULTIPLIER_STOPS;
				else
					d *= DAMPING_MULTIPLIER * df;

			/*}
			else
				d = 0.0f;*/

		}

		//settings.settq(mytqa);
		settings.setaccel(acc2);
		//text(L"ffb %f ", pow(float(abs(ffbMag) / float(IR_MAX)), 1.0f + settings.getMinForce() / 10000.0f * 3.0f)* float(IR_MAX) - acc2 * IR_MAX * 2.0f * in / 100.0f);

		pforce.lOffset = ffbMag   - acc2 * IR_MAX * 2.0f * in / 100.0f;
		//if (float(abs(ffbMag)) / IR_MAX < 0.1f)
		//	pforce.lOffset = ffbMag* (0.5f ) - acc2 * IR_MAX * 2.0f * in / 100.0f;
		//else if(ffbMag > 0)
		//	pforce.lOffset = IR_MAX*(1.056f*float((ffbMag))/IR_MAX -0.056f) - acc2 * IR_MAX * 2.0f * in/100.0f;
		//else
		//	pforce.lOffset = IR_MAX * (1.056f * float((ffbMag)) / IR_MAX + 0.056f) - acc2 * IR_MAX * 2.0f * in / 100.0f;

		//text( L"force 1 %.1f  force 2 %.1f force 3 %.1f ", ffbMag* (0.2f), ffbMag* (1.089f* float(ffbMag) / IR_MAX - 0.089f),float(ffbMag));
		//if(pforce.lOffset !=0)
		//text(L"ine %f accel %f", (float)(acc* IR_MAX* 1.0f), acc);
		didamp.lPositiveCoefficient = df / 100 * DI_MAX;
		didamp.lNegativeCoefficient = didamp.lPositiveCoefficient;
		difri.lPositiveCoefficient = fr / 1000 * DI_MAX;
		difri.lNegativeCoefficient = difri.lPositiveCoefficient;
		//pforce.lOffset += (int)d;


		if (pforce.lOffset > DI_MAX)
			pforce.lOffset = DI_MAX;
		else if (pforce.lOffset < -DI_MAX)
			pforce.lOffset = -DI_MAX;

		EnterCriticalSection(&effectCrit);


		if (effect == nullptr) {
			LeaveCriticalSection(&effectCrit);
			continue;
		}
		if (effectdamp == nullptr) {
			LeaveCriticalSection(&effectdCrit);
			continue;
		}
		if (effectfri == nullptr) {
			LeaveCriticalSection(&effectfCrit);
			continue;
		}

		HRESULT hr = effect->SetParameters(&dieff, DIEP_TYPESPECIFICPARAMS | DIEP_NORESTART);
		if (hr != DI_OK) {
			text(L"SetParameters returned 0x%x, requesting reacquire", hr);
			reacquireDIDevice();
		}

		HRESULT hrd = effectdamp->SetParameters(&dieffdamp, DIEP_TYPESPECIFICPARAMS);
		if (hrd != DI_OK) {
			text(L"SetParameters damp returned 0x%x, requesting reacquire", hrd);
			reacquireDIDevice();
		}

		HRESULT hrf = effectfri->SetParameters(&diefffri, DIEP_TYPESPECIFICPARAMS);
		if (hrf != DI_OK) {
			text(L"SetParameters damp returned 0x%x, requesting reacquire", hrf);
			reacquireDIDevice();
		}


		LeaveCriticalSection(&effectCrit);
		LeaveCriticalSection(&effectdCrit);
		LeaveCriticalSection(&effectfCrit);

	}

}

// Calculate FFB samples for the direct modes
DWORD WINAPI directFFBThread(LPVOID lParam) {
	HANDLE handles[1];
	char* data = nullptr;
	int numHandles = 0, dataLen = 0, lastGear = 0;
	float* speed = nullptr;
	float* swTorquePctST = nullptr;
	int STnumSamples = 0, STmaxIdx = 0, lastTrackSurface = -1;
	bool irConnected = false;
	float halfSteerMax = 0, lastTorque = 0, redline;
	bool inGarage = false;
	bool* isOnTrack = nullptr;

	using namespace std::chrono;
	high_resolution_clock::time_point sta3;
	high_resolution_clock::time_point sta2;
	high_resolution_clock::time_point sta4;
	high_resolution_clock::time_point sta5;
	high_resolution_clock::time_point sta6;
	high_resolution_clock::time_point sta0;
	high_resolution_clock::time_point sta7;
	duration<double> time_span;
	duration<double> time_span_2;



	


	UNREFERENCED_PARAMETER(lParam);
	int16_t mag;
	int16_t magoldglitch;
	float magold = 0.0f;
	float k;
	float r;
	float pct;
	float tqtel;
	float fmf;
	float acc = 0.0f;
	float mtq = 0.0f;
	float spd = 0.0f;
	float attackls = 0.0f;
	float saturationls = 0.0f;
	float attackhs = 0.0f;
	float saturationhs = 0.0f;
	float attack = 0.0f;
	float saturation = 0.0f;
	float factor = 0.0f;
	float mult = 0.0f;
	float lata;
	float latsat;
	float latmax;
	float g = 9.8;
	float lastSuspForce = 0, lastYawForce = 0;
	float recon[] = { 3.3,2.75,2.2,1.65,1.1,0.55,0,-0.55,-1.1,-1.65,-2.2,-2.75,-3.3 };
	float ffbavg[20] = { 0.0f };
	float ffbave = 0.0f;
	float s;
	//int r;
	__declspec(align(16)) float prod[12];
	LARGE_INTEGER start;

	while (true) {
		
		//text(L"%i", settings.getFfbType());
		sta0 = high_resolution_clock::now();
		spd =  settings.getspd();
		WaitForSingleObject(ffbEvent, INFINITE);
		if (
			settings.getFfbType() == 0 
			)
			continue;
		
		if (((ffbPacket.data[0] & 0xF0) >> 4) != vjDev)
			continue;

		mag = ((ffbPacket.data[3] << 8) + ffbPacket.data[2]);

		QueryPerformanceCounter(&start);
		//text(L"%i   ", mag);
		// sign extend
		force = mag;
		if (mag == 257) {

			//text(L"intercepted");
			mag = magoldglitch;
		}
		magoldglitch = mag;
		//text(L"forcedirect %i   ", mag);
		s = (float)mag;
		//text(L"foorce %f", (float)s);
		

		//inizio sezione riportata

		//text(L"mag %f ", s);


		tq[0] = s / IR_MAX * 100;
		
		fmf = settings.getDamp4() / 100;
		//text(L"tor %f", tq[1]);

		//smooth
		slr = settings.getslr();
		k = settings.getDamp0();
		float kf = 0.0f;

		//kf = (k * pow(k / 100, 1) + 10) / 10;

		//if (abs(tq[0] - tq[1]) > slr)
		//{
		//	if (tq[0] > tq[1])
		//		tq[0] = tq[1] + slr + (abs(tq[0] - tq[1]) - slr) * (1 - (1 - pow(1 - (100 - abs(tq[0] - tq[1])) / 100, kf)));//* (1-k/100); /// (0.02f * abs(tq[0] - tq[1]));//abs(tq[1] * slr/100); //* (1 / (1 + 0.0001 * pow(k, 2) * (abs(tq[0] - tq[1]) - slr))); /// (0.2f * abs(tq[0] - tq[1]));//abs(tq[1] * slr/100);
		//	else
		//		tq[0] = tq[1] - slr - (abs(tq[0] - tq[1]) - slr) * (1 - (1 - pow(1 - (100 - abs(tq[0] - tq[1])) / 100, kf))); //* (1-k/100); /// (0.02f * abs(tq[0] - tq[1]));//abs(tq[1] * slr/100); //* (1 / (1 + 0.0001 * pow(k, 2) * (abs(tq[0] - tq[1]) - slr))); /// (0.2f * abs(tq[0] - tq[1]));//abs(tq[1] * slr/100);
		//}
		if (abs(tq[0] - tq[1]) > slr)
		{
			
			if (tq[0] > tq[1])
				tq[0] = tq[1] + slr + (abs(tq[0] - tq[1]) - slr) * (1 - k / 100); //* (1-k/100); /// (0.02f * abs(tq[0] - tq[1]));//abs(tq[1] * slr/100); //* (1 / (1 + 0.0001 * pow(k, 2) * (abs(tq[0] - tq[1]) - slr))); /// (0.2f * abs(tq[0] - tq[1]));//abs(tq[1] * slr/100);
			else
				tq[0] = tq[1] - slr - (abs(tq[0] - tq[1]) - slr) * (1 - k / 100); //* (1-k/100); /// (0.02f * abs(tq[0] - tq[1]));//abs(tq[1] * slr/100); //* (1 / (1 + 0.0001 * pow(k, 2) * (abs(tq[0] - tq[1]) - slr))); /// (0.2f * abs(tq[0] - tq[1]));//abs(tq[1] * slr/100);
		
			//text(L"tq1 %.1f     tq0 %.1f      s %.1f", tq[1], tq[0], s / IR_MAX * 100);
		}

		tq[1] = tq[0];
		temp = 0.0f;
		ffbavg[19] = tq[0];
		ffbave = 0.0f;
		for (int i = 0; i < 20; i++)
		{
			ffbave = ffbave + (i/6.0f+1.0f)*ffbavg[i];
		}
		ffbave = ffbave / 51.666f;
		for (int i = 0; i < 20; i++)
		{
			ffbavg[i] = ffbavg[i + 1];
		}

		s = tq[0]; //temp / divider; //forza in percentuale smoothata

		pwmax = settings.getPwMax() / 100.0f;
		pwmin = settings.getPwMin() / 100.0f;
		pwspmax = settings.getPwSpMax() / 3.6f;
		pwspmin = settings.getPwSpMin() / 3.6f;
		saturationls = settings.getLatForceMax() / 10.0f;
		attackls = settings.getLatForceSat() / 10.0f;
		saturationhs = settings.getDamp5() / 10.0f;
		attackhs = settings.getDamp4() / 10.0f;
		//spd = *speed;
		//settings.setspd(*speed);


		//powersteer
		if (spd < pwspmin)
		{
			factor = pwmin;
			attack = attackls;
			saturation = saturationls;
		}


		if (spd >= pwspmin && spd < pwspmax)
		{
			factor = pwmin + (spd - pwspmin) * (pwmax - pwmin) / (pwspmax - pwspmin);
			attack = attackls + (spd - pwspmin) * (attackhs - attackls) / (pwspmax - pwspmin);
			saturation = saturationls + (spd - pwspmin) * (saturationhs - saturationls) / (pwspmax - pwspmin);
		}

		//text(L"att %.2f  sat  %.2f  spd %.2f", attack, saturation, spd);
		if (spd >= pwspmax)
		{
			factor = pwmax;
			attack = attackhs;
			saturation = saturationhs;
		}


		s = s / 100 * IR_MAX;




		//text(L"lata %.2f  latsat  %.2f  perc %.2f", lata, latsat,latsat*(lata/latmax));
		end = clock();
		//text(L"delay %f s", ((float)end - (float)sta) / float(CLOCKS_PER_SEC));

		if (s>0)//s / IR_MAX * 28.0f * (1.0f + factor * (attack) / (saturation - attack)) / (1.0f + s / IR_MAX * 28.0f * factor / (saturation - attack))>attack)
			mtq = s / float(IR_MAX) * 28.0f * (1.0f + factor * (attack) / (saturation - attack)) / (1.0f + s / float(IR_MAX) * 28.0f *  factor / (saturation - attack)) + settings.getaccel() * 0.03444;

		if (s<0)//s / IR_MAX * 28.0f * (1.0f + factor * (attack) / (saturation - attack)) / (1.0f - s / IR_MAX * 28.0f * factor / (saturation - attack)) < -attack)
			mtq = s / float(IR_MAX) * 28.0f * (1.0f +  factor * (attack) / (saturation - attack)) / (1.0f - s / float(IR_MAX) * 28.0f *  factor / (saturation - attack)) + settings.getaccel() * 0.03444;

			//mtq = (float)((1 * s)*(factor) / IR_MAX * 28.0f) + settings.getaccel() * 0.03444;

		//aggiunto il 14 Marzo 2023

		s = mtq/28.0f* IR_MAX;

		//text(L"  mtq %f  ",  mtq);


		//commentato il 14 Marzo 2023
		/*
		//if (saturation < (attack + 1))
		//	saturation = attack + 1;
		if (abs(mtq) > saturation)
			mtq = saturation;
		mult = 1.75f * ( factor * abs(abs(mtq) - attack) / (saturation - attack));
		
		if (mult > factor)
			mult = factor;

		//text(L"  mtq %f  ",  mtq);
		//text(L"delta %.1f    ",  (s - ffbave / 100.0f * IR_MAX) / IR_MAX * 28.0f);

		

		if (settings.getUseForceMap() && abs(mtq) > attack && abs(s - ffbave / 100.0f * IR_MAX) / IR_MAX * 28.0f<6.0f)
			s = ffbave/100.0f*IR_MAX * (1 - mult) + (s - ffbave / 100.0f * IR_MAX);
		else if (settings.getUseForceMap() && abs(mtq) > attack && abs(s - ffbave / 100.0f * IR_MAX) / IR_MAX * 28.0f >= 6.0f)
			s = ffbave / 100.0f * IR_MAX * (1 - mult) + (6.0f / 28.0f * IR_MAX)*abs(s - ffbave / 100.0f * IR_MAX)/ (s - ffbave / 100.0f * IR_MAX);
			
		*/
		//fine commento 14 Marzo 2023
		//text(L"  s %f  ", s);



		//text(L"s %.1f    ", s- ffbave / 100.0f * IR_MAX * (1 - mult));
		//text(L"s %.1f  ffbave %.1f  delta pc %.1f", s , ffbave / 100.0f * float(IR_MAX), abs(s - ffbave / 100.0f * float(IR_MAX)) / float(IR_MAX) * 100.0f);
		


		//sta = clock();
		//sta2 = clock();
		//magtemp = magold;
		int time = 0;
		//float rf = 0.5 + (100 - settings.getUndersteerFactor()) / 100.0f * 0.5;
		float rf = settings.getUndersteerFactor();
		//text(L"sop %f", rf);
		if (settings.getUseLatForce())
		{


			while (time < 15) //151 for 10kHz, 15 for 1kHz, 5 for 333Hz
			{
				sta3 = high_resolution_clock::now();
				time_span = duration_cast<duration<double>>(sta3 - sta2);
				if (time_span.count() >= 0.001) //0.0001 for 10kHz, 0.001 for 1kHz, 0.003 for 333Hz
				{
					//setFFB((float)(magold + (s - magold) * (1 / (1 + exp((75.0f - time) * (rf) / 10)))));
					setFFB((float)(magold + (1.0f - pow(1.0f - (time * 0.001f) / 0.015f, 10000.0f / (pow(rf, 2.0f)))) * (s - magold))); //0.0001 for 10kHz, 0.001 for 1kHz, 0.003 for 333Hz
					//text(L"rf %f", (75.0f - time)* rf/10);
					time = time + 1;
					sta2 = high_resolution_clock::now();

				}
			}
		}

		//if (settings.getReduceWhenParked()) {			
		//	time = 0;
		//	while (time < 13)
		//	{
		//		sta3 = clock();
		//		if (((float)sta3 - (float)sta2) / float(CLOCKS_PER_SEC) >= 0.001)
		//		{
		//			time = time + 1;
		//			sta2 = clock();
		//		}
		//	}

		//}

		//text(L" ffb direct %f speed %f ", s,spd, ((float)end - (float)sta) / float(CLOCKS_PER_SEC));

		//fine sezione riportata
		//text(L" accel %f s %f ", settings.getaccel(), (float)(settings.getaccel()* IR_MAX* 0.5f));
		//s = s - settings.getaccel() * IR_MAX * 0.5f;
		setFFB((float)s);
		magold = s;
		end = clock();
		
		//text(L"forcedir %f   ", mtq);
	}

	return 0;

}

void resetForces() {
	debug(L"Resetting forces");
	suspForce = 0;
	for (int i = 0; i < DIRECT_INTERP_SAMPLES; i++) {
		suspForceST[i] = 0;
		yawForce[i] = 0;
	}
	force = 0;
	setFFB(0);
}

boolean getCarName() {

	char buf[64];
	const char* ptr;
	int len = -1, carIdx = -1;

	car[0] = 0;

	// Get car idx
	if (!parseYaml(irsdk_getSessionInfoStr(), "DriverInfo:DriverCarIdx:", &ptr, &len))
		return false;

	if (len < 0 || len > sizeof(buf) - 1)
		return false;

	memcpy(buf, ptr, len);
	buf[len] = 0;
	carIdx = atoi(buf);

	// Get car path
	sprintf_s(buf, "DriverInfo:Drivers:CarIdx:{%d}CarPath:", carIdx);
	if (!parseYaml(irsdk_getSessionInfoStr(), buf, &ptr, &len))
		return false;
	if (len < 0 || len > sizeof(car) - 1)
		return false;

	memcpy(car, ptr, len);
	car[len] = 0;

	return true;

}

float getCarRedline() {

	char buf[64];
	const char* ptr;
	int len = -1;

	if (parseYaml(irsdk_getSessionInfoStr(), "DriverInfo:DriverCarRedLine:", &ptr, &len)) {

		if (len < 0 || len > sizeof(buf) - 1)
			return 8000.0f;

		memcpy(buf, ptr, len);
		buf[len] = 0;
		return strtof(buf, NULL);
	}

	return 8000.0f;

}

understeerCoefs* getCarUsteerCoeffs(char* car) {

	for (int i = 0; i < sizeof(usteerCoefs) / sizeof(usteerCoefs[0]); i++)
		if (!strcmp(car, usteerCoefs[i].car)) {
			debug(L"We have understeer coeffs for car %s", car);
			return &usteerCoefs[i];
		}

	debug(L"No understeer coeffs for car %s", car);
	return nullptr;

}

void clippingReport() {

	float clippedPerCent = samples > 0 ? (float)clippedSamples * 100.0f / samples : 0.0f;
	text(L"%.02f%% of samples were clipped", clippedPerCent);
	if (clippedPerCent > 2.5f)
		text(L"Consider increasing max force to reduce clipping");
	samples = clippedSamples = 0;

}

void logiRpmLed(float* rpm, float redline) {

	logiLedData.rpmData.rpm = *rpm / (redline * 0.90f);
	logiLedData.rpmData.rpmFirstLed = 0.65f;
	logiLedData.rpmData.rpmRedLine = 1.0f;

	ffdevice->Escape(&logiEscape);

}

void deviceChange() {

	debug(L"Device change notification");
	if (!onTrack) {
		debug(L"Not on track, processing device change");
		deviceChangePending = false;
		enumDirectInput();
		if (!settings.isFfbDevicePresent())
			releaseDirectInput();
	}
	else {
		debug(L"Deferring device change processing whilst on track");
		deviceChangePending = true;
	}

}

DWORD getDeviceVidPid(LPDIRECTINPUTDEVICE8 dev) {

	DIPROPDWORD dipdw;
	dipdw.diph.dwSize = sizeof(DIPROPDWORD);
	dipdw.diph.dwHeaderSize = sizeof(DIPROPHEADER);
	dipdw.diph.dwObj = 0;
	dipdw.diph.dwHow = DIPH_DEVICE;

	if (dev == nullptr)
		return 0;

	if (!SUCCEEDED(dev->GetProperty(DIPROP_VIDPID, &dipdw.diph)))
		return 0;

	return dipdw.dwData;

}

void minimise() {
	debug(L"Minimising window");
	Shell_NotifyIcon(NIM_ADD, &niData);
	ShowWindow(mainWnd, SW_HIDE);
}

void restore() {
	debug(L"Restoring window");
	Shell_NotifyIcon(NIM_DELETE, &niData);
	ShowWindow(mainWnd, SW_SHOW);
	BringWindowToTop(mainWnd);
}

int APIENTRY wWinMain(
	_In_ HINSTANCE hInstance,
	_In_opt_ HINSTANCE hPrevInstance,
	_In_ LPWSTR    lpCmdLine,
	_In_ int       nCmdShow
) {

	UNREFERENCED_PARAMETER(hPrevInstance);
	
	
	//license check, comment below to make public


	//Regex^ rxSubTitles = gcnew Regex("9");
	//String^ strFileIn = L"https://drive.google.com/uc?export=download&id=1vFW3vvMGuwZ6DroyKIgd4n9QP6SpcM20";
	//WebClient^ wc = gcnew WebClient();
	//StreamReader^ fileWebIn = gcnew StreamReader(wc->OpenRead(strFileIn));
	//String^ strData = "";

	

	//while (!fileWebIn->EndOfStream)
	//{
	//	strData = fileWebIn->ReadLine();
	//	if (rxSubTitles->IsMatch(strData))
	//	{
	//		// take ONLY the subtitle without additional decoration
	//		//Console::WriteLine(rxSubTitles->Match(strData)->Groups["subtitle"]->Value->ToString());
	//		return 0;
	//	}
	//}
	//fileWebIn->Close();

	////return 0;

	//end of license check

	if (StrStrW(lpCmdLine, CMDLINE_HGSVC)) {

		SERVICE_TABLE_ENTRYW SvcDispatchTable[] = {
			{ SVCNAME, (LPSERVICE_MAIN_FUNCTION)HidGuardian::SvcMain },
			{ NULL, NULL }
		};

		if (!StartServiceCtrlDispatcherW(SvcDispatchTable)) {
			HidGuardian::svcReportError(L"Failed to start service ctrl dispatcher");
			exit(1);
		}

		exit(0);

	}

	globalMutex = CreateMutex(NULL, false, L"Global\\irFFB_Mutex");



	if (GetLastError() == ERROR_ALREADY_EXISTS)
		exit(0);

	INITCOMMONCONTROLSEX ccEx;

	HANDLE handles[1];
	char* data = nullptr;
	bool irConnected = false;
	MSG msg;

	float* wheelForceMax = nullptr, *swTorque = nullptr, *swTorqueST = nullptr, *swTorquePctST = nullptr, *swTorquePctST_ST=nullptr, *steer = nullptr, *steerMax = nullptr;
	float* speed = nullptr, *throttle = nullptr, *rpm = nullptr;
	float* LFshockDeflST = nullptr, *RFshockDeflST = nullptr, *CFshockDeflST = nullptr;
	float* LRshockDeflST = nullptr, *RRshockDeflST = nullptr;
	float* vX = nullptr, *vY = nullptr;
	float* latAccel = nullptr, *yawRate = nullptr;
	float LFshockDeflLast = -10000, RFshockDeflLast = -10000, CFshockDeflLast = -10000;
	float LRshockDeflLast = -10000, RRshockDeflLast = -10000;
	bool* isOnTrack = nullptr;
	int* trackSurface = nullptr, *gear = nullptr;

	float mag = 0.0f;
	float magold = 0.0f;
	float mult = 0.0f;
	float recon[] = { 3.3,2.75,2.2,1.65,1.1,0.55,0,-0.55,-1.1,-1.65,-2.2,-2.75,-3.3 };
	float magtemp = 0.0f;


	bool inGarage = false;
	int numHandles = 0, dataLen = 0, lastGear = 0;
	int STnumSamples = 0, STmaxIdx = 0, lastTrackSurface = -1;
	float halfSteerMax = 0, lastTorque = 0, lastSuspForce = 0, redline;
	float yaw = 0.0f, yawFilter[DIRECT_INTERP_SAMPLES];

	understeerCoefs * usCoefs;

	ccEx.dwICC = ICC_WIN95_CLASSES | ICC_BAR_CLASSES | ICC_STANDARD_CLASSES;
	ccEx.dwSize = sizeof(ccEx);
	InitCommonControlsEx(&ccEx);

	HACCEL hAccelTable = LoadAccelerators(hInstance, MAKEINTRESOURCE(IDC_IRFFB));

	LoadStringW(hInstance, IDS_APP_TITLE, szTitle, MAX_LOADSTRING);
	LoadStringW(hInstance, IDC_IRFFB, szWindowClass, MAX_LOADSTRING);
	MyRegisterClass(hInstance);

	// Setup DI FFB effect
	pforce.dwMagnitude = 0;
	pforce.dwPeriod = INFINITE;
	pforce.dwPhase = 0;
	pforce.lOffset = 0;

	ZeroMemory(&dieff, sizeof(dieff));
	dieff.dwSize = sizeof(DIEFFECT);
	dieff.dwFlags = DIEFF_CARTESIAN | DIEFF_OBJECTOFFSETS;
	dieff.dwDuration = INFINITE;
	dieff.dwSamplePeriod = 0;
	dieff.dwGain = DI_FFNOMINALMAX;
	dieff.dwTriggerButton = DIEB_NOTRIGGER;
	dieff.dwTriggerRepeatInterval = 0;
	dieff.cAxes = 1;
	dieff.rgdwAxes = axes;
	dieff.rglDirection = dir;
	dieff.lpEnvelope = NULL;
	dieff.cbTypeSpecificParams = sizeof(DIPERIODIC);
	dieff.lpvTypeSpecificParams = &pforce;
	dieff.dwStartDelay = 0;

	ZeroMemory(&dieffdamp, sizeof(dieffdamp));

	dieffdamp.dwSize = sizeof(DIEFFECT);
	dieffdamp.dwFlags = DIEFF_CARTESIAN | DIEFF_OBJECTOFFSETS;
	dieffdamp.dwDuration = INFINITE;
	dieffdamp.dwSamplePeriod = 0;
	dieffdamp.dwGain = DI_FFNOMINALMAX;
	dieffdamp.dwTriggerButton = DIEB_NOTRIGGER;
	dieffdamp.dwTriggerRepeatInterval = 0;
	dieffdamp.cAxes = 1;
	dieffdamp.rgdwAxes = axes;
	dieffdamp.rglDirection = dir;
	dieffdamp.lpEnvelope = NULL;
	dieffdamp.cbTypeSpecificParams = sizeof(DICONDITION);
	dieffdamp.lpvTypeSpecificParams = &didamp;
	dieffdamp.dwStartDelay = 0;

	ZeroMemory(&didamp, sizeof(didamp));

	didamp.lOffset = 0;
	didamp.dwPositiveSaturation = 10000;
	didamp.dwNegativeSaturation = 10000;
	didamp.lPositiveCoefficient = 0;
	didamp.lNegativeCoefficient = 0;
	didamp.lDeadBand = 0;

	ZeroMemory(&diefffri, sizeof(diefffri));

	diefffri.dwSize = sizeof(DIEFFECT);
	diefffri.dwFlags = DIEFF_CARTESIAN | DIEFF_OBJECTOFFSETS;
	diefffri.dwDuration = INFINITE;
	diefffri.dwSamplePeriod = 0;
	diefffri.dwGain = DI_FFNOMINALMAX;
	diefffri.dwTriggerButton = DIEB_NOTRIGGER;
	diefffri.dwTriggerRepeatInterval = 0;
	diefffri.cAxes = 1;
	diefffri.rgdwAxes = axes;
	diefffri.rglDirection = dir;
	diefffri.lpEnvelope = NULL;
	diefffri.cbTypeSpecificParams = sizeof(DICONDITION);
	diefffri.lpvTypeSpecificParams = &difri;
	diefffri.dwStartDelay = 0;

	ZeroMemory(&difri, sizeof(difri));

	difri.lOffset = 0;
	difri.dwPositiveSaturation = 10000;
	difri.dwNegativeSaturation = 10000;
	difri.lPositiveCoefficient = 0;
	difri.lNegativeCoefficient = 0;
	difri.lDeadBand = 0;

	ZeroMemory(&logiLedData, sizeof(logiLedData));
	logiLedData.size = sizeof(logiLedData);
	logiLedData.version = 1;
	ZeroMemory(&logiEscape, sizeof(logiEscape));
	logiEscape.dwSize = sizeof(DIEFFESCAPE);
	logiEscape.dwCommand = 0;
	logiEscape.lpvInBuffer = &logiLedData;
	logiEscape.cbInBuffer = sizeof(logiLedData);

	InitializeCriticalSection(&effectCrit);

	if (!InitInstance(hInstance, nCmdShow))
		return FALSE;

	hidGuardian = HidGuardian::init(GetCurrentProcessId());
	if (StrStrW(lpCmdLine, CMDLINE_HGINST))
		hidGuardian->install();
	else if (StrStrW(lpCmdLine, CMDLINE_HGREPAIR))
		hidGuardian->repairService();

	fan = Fan::init();
	jetseat = JetSeat::init();
	if (!jetseat) {
		DeleteMenu(GetMenu(mainWnd), ID_SETTINGS_JETSEAT, MF_BYCOMMAND);
		DrawMenuBar(mainWnd);
	}

	memset(car, 0, sizeof(car));
	setCarStatus(car);
	setConnectedStatus(false);
	setOnTrackStatus(false);
	settings.readGenericSettings();
	settings.readRegSettings(car);

	if (settings.getStartMinimised())
		minimise();
	else
		restore();

	enumDirectInput();

	LARGE_INTEGER start;
	QueryPerformanceFrequency(&freq);
	timeBeginPeriod(1);
	initVJD();
	SetPriorityClass(GetCurrentProcess(), ABOVE_NORMAL_PRIORITY_CLASS);

	SetThreadPriority(
		CreateThread(NULL, 0, readWheelThread, NULL, 0, NULL), THREAD_PRIORITY_HIGHEST
	);
	SetThreadPriority(
		CreateThread(NULL, 0, directFFBThread, NULL, 0, NULL), THREAD_PRIORITY_HIGHEST
	);
	//text(L"direct ffb thread created ");

	debug(L"Init complete, entering mainloop");


	while (TRUE) {
		sta = clock();
		
		DWORD res;
		const irsdk_header * hdr = NULL;

		if (
			irsdk_startup() && (hdr = irsdk_getHeader()) &&
			hdr->status & irsdk_stConnected && hdr->bufLen != dataLen && hdr->bufLen != 0
			) {

			debug(L"telem New iRacing session");

			handles[0] = hDataValidEvent;
			numHandles = 1;

			if (data != NULL)
				free(data);

			dataLen = irsdk_getHeader()->bufLen;
			data = (char*)malloc(dataLen);
			setConnectedStatus(true);

			if (getCarName() && settings.getUseCarSpecific()) {
				setCarStatus(car);
				settings.readSettingsForCar(car);
			}
			else
				setCarStatus(nullptr);

			redline = getCarRedline();
			debug(L"Redline is %d rpm", (int)redline);

			usCoefs =  getCarUsteerCoeffs(car);
			//EnableWindow(settings.getUndersteerWnd()->trackbar,  usCoefs != nullptr);
			//EnableWindow(settings.getUndersteerWnd()->value,  usCoefs != nullptr);
			//EnableWindow(settings.getUndersteerOffsetWnd()->trackbar, usCoefs != nullptr);
			//EnableWindow(settings.getUndersteerOffsetWnd()->value, usCoefs != nullptr);

			//Inform iRacing of the maxForce setting
			irsdk_broadcastMsg(irsdk_BroadcastFFBCommand, irsdk_FFBCommand_MaxForce, (float)settings.getMaxForce());

			swTorque = floatvarptr(data, "SteeringWheelTorque");
			wheelForceMax = floatvarptr(data, "SteeringWheelPeakForceNm");
			swTorqueST = floatvarptr(data, "SteeringWheelTorque_ST");
			swTorquePctST = floatvarptr(data, "SteeringWheelPctTorqueSign");
			swTorquePctST_ST = floatvarptr(data, "SteeringWheelPctTorqueSignStops");

			steer = floatvarptr(data, "SteeringWheelAngle");
			steerMax = floatvarptr(data, "SteeringWheelAngleMax");
			speed = floatvarptr(data, "Speed");

			throttle = floatvarptr(data, "Throttle");
			rpm = floatvarptr(data, "RPM");
			gear = intvarptr(data, "Gear");
			isOnTrack = boolvarptr(data, "IsOnTrack");

			trackSurface = intvarptr(data, "PlayerTrackSurface");
			vX = floatvarptr(data, "VelocityX");
			vY = floatvarptr(data, "VelocityY");

			latAccel = floatvarptr(data, "LatAccel");
			yawRate = floatvarptr(data, "YawRate");

			RFshockDeflST = floatvarptr(data, "RFshockDefl_ST");
			LFshockDeflST = floatvarptr(data, "LFshockDefl_ST");
			LRshockDeflST = floatvarptr(data, "LRshockDefl_ST");
			RRshockDeflST = floatvarptr(data, "RRshockDefl_ST");
			CFshockDeflST = floatvarptr(data, "CFshockDefl_ST");

			int swTorqueSTidx = irsdk_varNameToIndex("SteeringWheelTorque_ST");
			STnumSamples = irsdk_getVarHeaderEntry(swTorqueSTidx)->count;
			STmaxIdx = STnumSamples - 1;

			lastTorque = 0.0f;
			onTrack = false;
			resetForces();
			irConnected = true;
			timeBeginPeriod(1);

		}
		if (speed == nullptr)
			settings.setspd(0.0f);
		else
			settings.setspd(*speed);
		res = MsgWaitForMultipleObjects(numHandles, handles, FALSE, 1000, QS_ALLINPUT);

		QueryPerformanceCounter(&start);

		if (numHandles > 0 && res == numHandles - 1 && irsdk_getNewData(data)) {

			if (onTrack && !*isOnTrack) {
				debug(L"No longer on track");
				onTrack = false;
				setOnTrackStatus(onTrack);
				lastTorque = lastSuspForce = 0.0f;
				resetForces();
				fan->setManualSpeed();
				clippingReport();
			}

			else if (!onTrack && *isOnTrack) {
				debug(L"Now on track");
				onTrack = true;
				setOnTrackStatus(onTrack);
				RFshockDeflLast = LFshockDeflLast =
					LRshockDeflLast = RRshockDeflLast =
					CFshockDeflLast = -10000.0f;
				clippedSamples = samples = lastGear = 0;
				memset(yawFilter, 0, DIRECT_INTERP_SAMPLES * sizeof(float));
			}

			if (*trackSurface != lastTrackSurface) {
				debug(L"Track surface is now: %d", *trackSurface);
				lastTrackSurface = *trackSurface;
			}

			if (jetseat && jetseat->isEnabled()) {
				if (*isOnTrack && *rpm > 0.0f) {
					jetseat->startEngineEffect();
					jetseat->updateEngineEffect(*rpm * 100.0f / redline);
				}
				else
					jetseat->stopEngineEffect();
			}

			if (ffdevice && logiWheel)
				logiRpmLed(rpm, redline);

			yaw = 0.0f;

			//if (*speed > 2.0f) {
			//
			//    float bumpsFactor = settings.getBumpsFactor();
			//    float sopFactor = settings.getSopFactor();
			//    float sopOffset = settings.getSopOffset();

			//    bool use360  = settings.getUse360ForDirect();
			//    int ffbType = settings.getFfbType();

			//    if (*speed > 5.0f) {

			//        float halfMaxForce = (float)(*wheelForceMax / 2);
			//        float r = *vY / *vX;
			//        float sa, asa, ar = abs(r);
			//        float reqSteer, uSteer;

			//        if (*vX < 0.0f)
			//            r = -r;

			//        if (ar > 1.0f) {
			//            sa = csignf(0.785f, r);
			//            asa = 0.785f;
			//            yaw = minf(maxf(sa * sopFactor, -halfMaxForce), halfMaxForce);
			//        }
			//        else {
			//            sa = 0.78539816339745f * r + 0.273f * r * (1.0f - ar);
			//            asa = abs(sa);
			//            if (asa > sopOffset) {
			//                sa -= csignf(sopOffset, sa);
			//                yaw =
			//                    minf(
			//                        maxf(
			//                            sa * (2.0f - asa) * sopFactor,
			//                            -halfMaxForce
			//                        ),
			//                        halfMaxForce
			//                    );
			//            }
			//        }
			//        
			//        if (jetseat && jetseat->isEnabled() && asa > sopOffset)
			//            jetseat->yawEffect(sa);

			//        if (usCoefs != nullptr && settings.getUndersteerFactor() > 0.0f) {

			//            reqSteer = abs((*yawRate * usCoefs->yawRateMult) / *speed + *latAccel / usCoefs->latAccelDiv);
			//            uSteer = minf(abs(*steer) - reqSteer - USTEER_MIN_OFFSET - settings.getUndersteerOffset(), 1.0f);

			//            if (uSteer > 0.0f)
			//                yaw -= uSteer * settings.getUndersteerFactor() * USTEER_MULTIPLIER * *swTorque;

			//        }

			//    }

			//    if (
			//        LFshockDeflST != nullptr && RFshockDeflST != nullptr && bumpsFactor != 0.0f
			//    ) {

			//        if (LFshockDeflLast != -10000.0f) {

			//            
			//            if (jetseat && jetseat->isEnabled()) {
			//                float LFd = LFshockDeflST[STmaxIdx] - LFshockDeflLast;
			//                float RFd = RFshockDeflST[STmaxIdx] - RFshockDeflLast;

			//                if (LFd > 0.0025f || RFd > 0.0025f)
			//                    jetseat->fBumpEffect(LFd * 220.0f, RFd * 220.0f);
			//            }
			//            
			//        }

			//        RFshockDeflLast = RFshockDeflST[STmaxIdx];
			//        LFshockDeflLast = LFshockDeflST[STmaxIdx];

			//    }
			//    else if (CFshockDeflST != nullptr && bumpsFactor != 0) {

			//        if (CFshockDeflLast != -10000.0f) {
			//        
			//            
			//            if (jetseat && jetseat->isEnabled()) {
			//                float CFd = CFshockDeflST[STmaxIdx] - CFshockDeflLast;
			//                if  (CFd > 0.0025f)
			//                    jetseat->fBumpEffect(CFd * 220.0f, CFd * 220.0f);
			//            }

			//        }
			//        
			//        CFshockDeflLast = CFshockDeflST[STmaxIdx];

			//    }

			//    if (jetseat && jetseat->isEnabled() && LRshockDeflST != nullptr) {
			//        float LRd = LRshockDeflST[STmaxIdx] - LRshockDeflLast;
			//        float RRd = RRshockDeflST[STmaxIdx] - RRshockDeflLast;

			//        if (LRd > 0.0025f || RRd > 0.0025f)
			//            jetseat->rBumpEffect(LRd * 220.0f, RRd * 220.0f);

			//        LRshockDeflLast = LRshockDeflST[STmaxIdx];
			//        RRshockDeflLast = RRshockDeflST[STmaxIdx];
			//    }

			//    stopped = false;

			//}
			//else
			//    stopped = true;

			//if (*isOnTrack)
			//    fan->setSpeed(*speed);

			//if (jetseat && jetseat->isEnabled() && *gear != lastGear) {
			//    jetseat->gearEffect();
			//    lastGear = *gear;
			//}

			//for (int i = 0; i < DIRECT_INTERP_SAMPLES; i++) {

			//    yawFilter[i] = yaw * firc6[i];

			//    yawForce[i] =
			//        yawFilter[0] + yawFilter[1] + yawFilter[2] +
			//            yawFilter[3] + yawFilter[4] + yawFilter[5];

			//}

			//halfSteerMax = *steerMax / 2.0f;
			//if (abs(halfSteerMax) < 8.0f && abs(*steer) > halfSteerMax - STOPS_MAXFORCE_RAD * 2.0f)
			//	nearStops = true;
			//else
				nearStops = false;

			if (
				!*isOnTrack ||
				settings.getFfbType() == FFBTYPE_DIRECT_FILTER ||
				settings.getFfbType() == FFBTYPE_DIRECT_FILTER_720
				)
				continue;

			//Bump stops
				/*if (abs(halfSteerMax) < 8.0f && abs(*steer) > halfSteerMax) {

					float factor, invFactor;

					if (*steer > 0) {
						factor = (-(*steer - halfSteerMax)) / STOPS_MAXFORCE_RAD;
						factor = maxf(factor, -1.0f);
						invFactor = 1.0f + factor;
					}
					else {
						factor = (-(*steer + halfSteerMax)) / STOPS_MAXFORCE_RAD;
						factor = minf(factor, 1.0f);
						invFactor = 1.0f - factor;
					}

					setFFB((int)(factor * DI_MAX + scaleTorque(*swTorque) * invFactor));
					continue;

				}*/

			// Telemetry FFB
			switch (settings.getFfbType()) {

			case FFBTYPE_360HZ: {


				using namespace std::chrono;
				high_resolution_clock::time_point sta3;
				high_resolution_clock::time_point sta2;
				duration<double> time_span;

				float k;
				float r;
				float pct;
				float fmf;
				float acc = 0.0f;
				float mtq = 0.0f;

				float lata;
				float latsat;
				float latmax;
				float g = 9.8;
				float lastSuspForce = 0, lastYawForce = 0;


				pct = *swTorquePctST * 100.0f;
				tq[0] = pct;
				fmf = settings.getDamp4() / 100;
				//text(L" %f ", pct / 100 * IR_MAX);

				//smooth
				slr = settings.getslr();
				k = settings.getDamp0();
				float kf = 0.0f;

				kf = (k * pow(k / 100, 1) + 10) / 10;

				if (abs(tq[0] - tq[1]) > slr)
				{
					if (tq[0] > tq[1])
						tq[0] = tq[1] + slr + (abs(tq[0] - tq[1]) - slr) * (1 - k / 100); //* (1-k/100); /// (0.02f * abs(tq[0] - tq[1]));//abs(tq[1] * slr/100); //* (1 / (1 + 0.0001 * pow(k, 2) * (abs(tq[0] - tq[1]) - slr))); /// (0.2f * abs(tq[0] - tq[1]));//abs(tq[1] * slr/100);
					else
						tq[0] = tq[1] - slr - (abs(tq[0] - tq[1]) - slr) * (1 - k / 100); //* (1-k/100); /// (0.02f * abs(tq[0] - tq[1]));//abs(tq[1] * slr/100); //* (1 / (1 + 0.0001 * pow(k, 2) * (abs(tq[0] - tq[1]) - slr))); /// (0.2f * abs(tq[0] - tq[1]));//abs(tq[1] * slr/100);
				}

				tq[1] = tq[0];
				temp = 0.0f;


				mag = tq[0]; //temp / divider; //forza in percentuale smoothata

				pwmax = settings.getPwMax() / 100;
				pwmin = settings.getPwMin() / 100;
				pwspmax = settings.getPwSpMax() / 3.6;
				pwspmin = settings.getPwSpMin() / 3.6;
				settings.setspd(*speed);
				settings.setpct(pct);
				lat[0] = abs(*latAccel / g);
				lata = 0.0f;
				float saturationls = settings.getLatForceMax() / 10.0f;
				float attackls = settings.getLatForceSat() / 10.0f;
				float saturationhs = settings.getDamp4() / 10.0f;
				float attackhs = settings.getDamp5() / 10.0f;
				float attack = 0.0f;
				float saturation = 0.0f;
				float spd = *speed;
				float factor = 0.0f;
				//settings.setspd(*speed);


				//powersteer
				if (spd < pwspmin)
				{
					factor = pwmin;
					attack = attackls;
					saturation = saturationls;
				}


				if (spd >= pwspmin && spd < pwspmax)
				{
					factor = pwmin + (spd - pwspmin) * (pwmax - pwmin) / (pwspmax - pwspmin);
					attack = attackls + (spd - pwspmin) * (attackhs - attackls) / (pwspmax - pwspmin);
					saturation = saturationls + (spd - pwspmin) * (saturationhs - saturationls) / (pwspmax - pwspmin);
				}


				if (spd >= pwspmax)
				{
					factor = pwmax;
					attack = attackhs;
					saturation = saturationhs;
				}


				mag = mag / 100 * IR_MAX;



				//text(L"lata %.2f  latsat  %.2f  perc %.2f", lata, latsat,latsat*(lata/latmax));
				end = clock();
				//text(L"delay %f s", ((float)end - (float)sta) / float(CLOCKS_PER_SEC));


				if (mag > 0)//s / IR_MAX * 28.0f * (1.0f + factor * (attack) / (saturation - attack)) / (1.0f + s / IR_MAX * 28.0f * factor / (saturation - attack))>attack)
					mtq = mag / IR_MAX * 28.0f * (1.0f + factor * (attack) / (saturation - attack)) / (1.0f + mag / IR_MAX * 28.0f * factor / (saturation - attack)) + settings.getaccel() * 0.03444;

				if (mag < 0)//s / IR_MAX * 28.0f * (1.0f + factor * (attack) / (saturation - attack)) / (1.0f - s / IR_MAX * 28.0f * factor / (saturation - attack)) < -attack)
					mtq = mag / IR_MAX * 28.0f * (1.0f + factor * (attack) / (saturation - attack)) / (1.0f - mag / IR_MAX * 28.0f * factor / (saturation - attack)) + settings.getaccel() * 0.03444;

				//mtq = (float)((1 * s)*(factor) / IR_MAX * 28.0f) + settings.getaccel() * 0.03444;


			//if (saturation < (attack + 1))
			//	saturation = attack + 1;
				if (abs(mtq) > saturation)
					mtq = saturation;
				mult = 1 * (factor * abs(abs(mtq) - attack) / (saturation - attack));

				if (mult > factor)
					mult = factor;



				//text(L"mag %f  mtq %f mult %f ", mag / IR_MAX * 28.0f, mtq,mult);
				if (settings.getUseForceMap() && abs(mtq) > attack)
					mag = mag * (1 - mult);
				//text(L"magafter tele %f    ", mag / IR_MAX * 28.0f);


				//sta = clock();
				//sta2 = clock();
				//magtemp = magold;
				float time = 0.0f;
				float rf = settings.getUndersteerFactor();
				//text(L"sop %f", rf);
				sta1 = clock();
				//text(L"ffb pace %f s", (((float)sta1 - (float)sta) / float(CLOCKS_PER_SEC)));
				
				if (settings.getUseLatForce())
				{


					while (time < 15)//151 for 10kHz, 15 for 1kHz, 5 for 333Hz
					{
						sta3 = high_resolution_clock::now();
						time_span = duration_cast<duration<double>>(sta3 - sta2);
						if (time_span.count() >= 0.001)//0.0001 for 10kHz, 0.001 for 1kHz, 0.003 for 333Hz
						{
							//setFFB((float)(magold + (s - magold) * (1 / (1 + exp((75.0f - time) * (rf) / 10)))));
							setFFB((float)(magold + (1 - pow(1 - (time * 0.001) / 0.015, 10000 / (pow(rf, 2)))) * (mag - magold)));//0.0001 for 10kHz, 0.001 for 1kHz, 0.003 for 333Hz
							//text(L"rf %f", (75.0f - time)* rf/10);
							time = time + 1;
							sta2 = high_resolution_clock::now();

						}
					}
				}

				//sta = clock();
				//text(L"ffb pace %f s", (((float)sta - (float)sta1) / float(CLOCKS_PER_SEC)));

				magold = mag;
				setFFB((float)(mag));
				//text(L"force360 %f forcestop %f  ", mag);


			}
								break;

			//case FFBTYPE_360HZ_INTERP: {

			//	float diff = (swTorqueST[0] - lastTorque) / 2.0f;
			//	float sdiff = (suspForceST[0] - lastSuspForce) / 2.0f;
			//	int force, iMax = STmaxIdx << 1;

			//	setFFB(
			//		scaleTorque(
			//			lastTorque + diff + lastSuspForce + sdiff + yawForce[0]
			//		)
			//	);

			//	for (int i = 0; i < iMax; i++) {

			//		int idx = i >> 1;

			//		if (i & 1) {
			//			diff = (swTorqueST[idx + 1] - swTorqueST[idx]) / 2.0f;
			//			sdiff = (suspForceST[idx + 1] - suspForceST[idx]) / 2.0f;
			//			force =
			//				scaleTorque(
			//					swTorqueST[idx] + diff + suspForceST[idx] +
			//					sdiff + yawForce[idx]
			//				);
			//		}
			//		else
			//			force =
			//			scaleTorque(
			//				swTorqueST[idx] + suspForceST[idx] + yawForce[idx]
			//			);

			//		sleepSpinUntil(&start, 0, 1380 * (i + 1));
			//		setFFB(force);

			//	}

			//	sleepSpinUntil(&start, 0, 1380 * (iMax + 1));
			//	setFFB(
			//		scaleTorque(
			//			swTorqueST[STmaxIdx] + suspForceST[STmaxIdx] + yawForce[STmaxIdx]
			//		)
			//	);
			//	lastTorque = swTorqueST[STmaxIdx];
			//	lastSuspForce = suspForceST[STmaxIdx];

			//}
			//						   break;

			}


		}

		// Did we lose iRacing?
		if (numHandles > 0 && !(hdr->status & irsdk_stConnected)) {
			debug(L"Disconnected from iRacing");
			numHandles = 0;
			dataLen = 0;
			if (data != NULL) {
				free(data);
				data = NULL;
			}
			resetForces();
			onTrack = false;
			setOnTrackStatus(onTrack);
			setConnectedStatus(false);
			fan->setManualSpeed();
			timeEndPeriod(1);
			if (settings.getUseCarSpecific() && car[0] != 0)
				settings.writeSettingsForCar(car);
		}

		// Window messages
		if (res == numHandles) {

			while (PeekMessage(&msg, NULL, 0, 0, PM_REMOVE)) {
				if (msg.message == WM_QUIT)
					DestroyWindow(mainWnd);
				if (!IsDialogMessage(mainWnd, &msg)) {
					if (!TranslateAccelerator(msg.hwnd, hAccelTable, &msg)) {
						TranslateMessage(&msg);
						DispatchMessage(&msg);
					}
				}
			}

		}

	}

	return (int)msg.wParam;

}

ATOM MyRegisterClass(HINSTANCE hInstance) {

	WNDCLASSEXW wcex;

	wcex.cbSize = sizeof(WNDCLASSEX);

	wcex.style = CS_HREDRAW | CS_VREDRAW;
	wcex.lpfnWndProc = WndProc;
	wcex.cbClsExtra = 0;
	wcex.cbWndExtra = 0;
	wcex.hInstance = hInstance;
	wcex.hIcon = LoadIcon(hInstance, MAKEINTRESOURCE(IDI_IRFFB));
	wcex.hCursor = LoadCursor(nullptr, IDC_ARROW);
	wcex.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
	wcex.lpszMenuName = MAKEINTRESOURCEW(IDC_IRFFB);
	wcex.lpszClassName = szWindowClass;
	wcex.hIconSm = LoadIcon(wcex.hInstance, MAKEINTRESOURCE(IDI_SMALL));

	return RegisterClassExW(&wcex);

}

LRESULT CALLBACK EditWndProc(HWND wnd, UINT msg, WPARAM wParam, LPARAM lParam, UINT_PTR subId, DWORD_PTR rData) {

	if (msg == WM_CHAR) {

		wchar_t buf[8];

		if (subId == EDIT_FLOAT) {

			if (GetWindowTextW(wnd, buf, 8) && StrChrIW(buf, L'.') && wParam == '.')
				return 0;

			if (
				!(
				(wParam >= L'0' && wParam <= L'9') ||
					wParam == L'.' ||
					wParam == VK_RETURN ||
					wParam == VK_DELETE ||
					wParam == VK_BACK
					)
				)
				return 0;

			LRESULT ret = DefSubclassProc(wnd, msg, wParam, lParam);

			wchar_t* end;
			float val = 0.0f;

			GetWindowText(wnd, buf, 8);
			val = wcstof(buf, &end);
			if (end - buf == wcslen(buf))
				SendMessage(GetParent(wnd), WM_EDIT_VALUE, reinterpret_cast<WPARAM&>(val), (LPARAM)wnd);

			return ret;

		}
		else {

			if (
				!(
				(wParam >= L'0' && wParam <= L'9') ||
					wParam == VK_RETURN ||
					wParam == VK_DELETE ||
					wParam == VK_BACK
					)
				)
				return 0;

			LRESULT ret = DefSubclassProc(wnd, msg, wParam, lParam);
			GetWindowText(wnd, buf, 8);
			int val = _wtoi(buf);
			SendMessage(GetParent(wnd), WM_EDIT_VALUE, (WPARAM)val, (LPARAM)wnd);
			return ret;

		}

	}

	return DefSubclassProc(wnd, msg, wParam, lParam);

}

HWND combo(HWND parent, wchar_t* name, int x, int y) {

	CreateWindowW(
		L"STATIC", name,
		WS_CHILD | WS_VISIBLE,
		x, y, 300, 20, parent, NULL, hInst, NULL
	);
	return
		CreateWindow(
			L"COMBOBOX", nullptr,
			CBS_DROPDOWNLIST | WS_CHILD | WS_VISIBLE | WS_OVERLAPPED | WS_TABSTOP,
			x + 12, y + 26, 300, 240, parent, nullptr, hInst, nullptr
		);

}

sWins_t* slider(HWND parent, wchar_t* name, int x, int y, wchar_t* start, wchar_t* end, bool floatData) {

	sWins_t* wins = (sWins_t*)malloc(sizeof(sWins_t));

	wins->label = CreateWindowW(
		L"STATIC", name,
		WS_CHILD | WS_VISIBLE,
		x, y, 300, 20, parent, NULL, hInst, NULL
	);

	wins->value = CreateWindowW(
		L"EDIT", L"",
		WS_CHILD | WS_VISIBLE | WS_BORDER | WS_TABSTOP | ES_CENTER,
		x + 210, y, 50, 20, parent, NULL, hInst, NULL
	);

	SetWindowSubclass(wins->value, EditWndProc, floatData ? 1 : 0, 0);

	SendMessage(wins->value, EM_SETLIMITTEXT, 5, 0);

	wins->trackbar = CreateWindowExW(
		0, TRACKBAR_CLASS, name,
		WS_CHILD | WS_VISIBLE | WS_TABSTOP | TBS_TOOLTIPS | TBS_TRANSPARENTBKGND,
		x + 40, y + 26, 240, 30,
		parent, NULL, hInst, NULL
	);

	HWND buddyLeft = CreateWindowEx(
		0, L"STATIC", start,
		SS_LEFT | WS_CHILD | WS_VISIBLE,
		0, 0, 40, 20, parent, NULL, hInst, NULL
	);
	SendMessage(wins->trackbar, TBM_SETBUDDY, (WPARAM)TRUE, (LPARAM)buddyLeft);

	HWND buddyRight = CreateWindowEx(
		0, L"STATIC", end,
		SS_RIGHT | WS_CHILD | WS_VISIBLE,
		0, 0, 52, 20, parent, NULL, hInst, NULL
	);
	SendMessage(wins->trackbar, TBM_SETBUDDY, (WPARAM)FALSE, (LPARAM)buddyRight);

	return wins;

}

HWND checkbox(HWND parent, wchar_t* name, int x, int y) {

	return
		CreateWindowEx(
			0, L"BUTTON", name,
			BS_CHECKBOX | BS_MULTILINE | WS_CHILD | WS_TABSTOP | WS_VISIBLE,
			x, y, 360, 58, parent, nullptr, hInst, nullptr
		);

}

BOOL InitInstance(HINSTANCE hInstance, int nCmdShow) {

	DEV_BROADCAST_DEVICEINTERFACE devFilter;

	hInst = hInstance;

	mainWnd = CreateWindowW(
		szWindowClass, szTitle,
		WS_OVERLAPPEDWINDOW ^ WS_THICKFRAME,
		CW_USEDEFAULT, CW_USEDEFAULT, 1848, 1000,
		NULL, NULL, hInst, NULL
	);

	if (!mainWnd)
		return FALSE;

	memset(&niData, 0, sizeof(niData));
	niData.uVersion = NOTIFYICON_VERSION;
	niData.cbSize = NOTIFYICONDATA_V1_SIZE;
	niData.hWnd = mainWnd;
	niData.uID = 1;
	niData.uFlags = NIF_ICON | NIF_MESSAGE;
	niData.uCallbackMessage = WM_TRAY_ICON;
	niData.hIcon = LoadIcon(hInst, MAKEINTRESOURCE(IDI_SMALL));

	settings.setDevWnd(combo(mainWnd, L"FFB device:", 44, 40));
	settings.setFfbWnd(combo(mainWnd, L"FFB type:", 44, 120));
	settings.setMinWnd(slider(mainWnd, L"Min Dyn Damp:", 1396, 40, L"0", L"100", false));
	settings.setMaxWnd(slider(mainWnd, L"Max force:", 460, 760, L"5 Nm", L"100 Nm", false));
	settings.setDampingWnd(slider(mainWnd, L"Max Damping:", 928, 280, L"0", L"100", true));

	settings.setUndersteerWnd(slider(mainWnd, L"Recon factor:", 460, 680, L"0", L"100", true));
	settings.setUndersteerOffsetWnd(slider(mainWnd, L"Understeer offset:", 3000, 160, L"0", L"100", true));
	settings.setSopWnd(slider(mainWnd, L"Min Inertia:", 928, 520, L"0", L"100", true));
	settings.setBumpsWnd(slider(mainWnd, L"Max Inertia:", 928, 600, L"0", L"100", true));
	settings.setSopOffsetWnd(slider(mainWnd, L"Min Dyn damp spread (%):", 1396, 120, L"0", L"100", true));

	settings.setPwMinWnd(slider(mainWnd, L"Low speed reduction (%):", 460, 200, L"0 %", L"100 %", true));
	settings.setPwMaxWnd(slider(mainWnd, L"High speed reduction (%):", 460, 280, L"0 %", L"100 %", true));
	settings.setPwSpMinWnd(slider(mainWnd, L"Powersteering min speed (kph):", 460, 40, L"1 kph", L"300 kph", true));
	settings.setPwSpMaxWnd(slider(mainWnd, L"Powersteering max speed (kph):", 460, 120, L"1 kph", L"300 kph", true));

	settings.setLatForceSatWnd(slider(mainWnd, L"PS attack low speed (Nm):", 460, 360, L"0", L"30", true));
	settings.setLatForceMaxWnd(slider(mainWnd, L"PS saturation low speed (Nm):", 460, 440, L"0", L"30", true));

	settings.setDamp0Wnd(slider(mainWnd, L"Torque slew rate coefficient:", 928, 40, L"0", L"100", true));
	settings.setDamp1Wnd(slider(mainWnd, L"Min Damping:", 928, 200, L"0", L"100", true));
	settings.setDamp2Wnd(slider(mainWnd, L"Max Friction:", 928, 440, L"0", L"100", true));
	settings.setDamp3Wnd(slider(mainWnd, L"Min Friction:", 928, 360, L"0", L"100", true));
	settings.setDamp4Wnd(slider(mainWnd, L"PS attack high speed (Nm):", 460, 520, L"0", L"30", true));
	settings.setDamp5Wnd(slider(mainWnd, L"PS saturation high speed (Nm):", 460, 600, L"0", L"30", true));
	settings.setDamp6Wnd(slider(mainWnd, L"Max Dyn Damp:", 1396, 200, L"0", L"100", true));
	settings.setDamp7Wnd(slider(mainWnd, L"Max Dyn damp spread (%):", 1396, 280, L"0", L"100", true));
	settings.setslrWnd(slider(mainWnd, L"Torque slew rate threshold:", 928, 120, L"1", L"200", true));

	settings.setUseForceMapWnd(
		checkbox(mainWnd, L" Use Powersteer?", 460, 830)
	);

	settings.setUseLatForceWnd(
		checkbox(mainWnd, L" Use Recon?", 928, 830)
	);

	settings.setUse360Wnd(
		checkbox(
			mainWnd,
			L" Use 360 Hz telemetry for suspension effects\r\n in direct modes?",
			3000, 340
		)
	);
	settings.setCarSpecificWnd(
		checkbox(mainWnd, L" Use car specific settings?", 44, 830)
	);
	settings.setReduceWhenParkedWnd(
		checkbox(mainWnd, L" Use Direct Delay?", 3000, 680)
	);
	settings.setRunOnStartupWnd(
		checkbox(mainWnd, L" Run on startup?", 44, 200)
	);
	settings.setStartMinimisedWnd(
		checkbox(mainWnd, L" Start minimised?", 44, 240)
	);
	settings.setDebugWnd(
		checkbox(mainWnd, L"Debug logging?", 44, 280)
	);

	int statusParts[] = { 256, 424, 864 };

	statusWnd = CreateWindowEx(
		0, STATUSCLASSNAME, NULL,
		WS_CHILD | WS_VISIBLE,
		0, 0, 0, 0, mainWnd, NULL, hInst, NULL
	);
	SendMessage(statusWnd, SB_SETPARTS, 3, LPARAM(statusParts));

	textWnd = CreateWindowEx(
		WS_EX_CLIENTEDGE, L"EDIT", L"",
		WS_VISIBLE | WS_VSCROLL | WS_CHILD | ES_LEFT | ES_MULTILINE | ES_AUTOVSCROLL,
		32, 372, 376, 240,
		mainWnd, NULL, hInst, NULL
	);
	SendMessage(textWnd, EM_SETLIMITTEXT, WPARAM(256000), 0);

	ShowWindow(mainWnd, SW_HIDE);
	UpdateWindow(mainWnd);

	memset(&devFilter, 0, sizeof(devFilter));
	devFilter.dbcc_classguid = GUID_DEVINTERFACE_HID;
	devFilter.dbcc_size = sizeof(devFilter);
	devFilter.dbcc_devicetype = DBT_DEVTYP_DEVICEINTERFACE;
	RegisterDeviceNotificationW(mainWnd, &devFilter, DEVICE_NOTIFY_WINDOW_HANDLE);

	return TRUE;

}

LRESULT CALLBACK WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam) {

	HWND wnd = (HWND)lParam;

	switch (message) {

	case WM_COMMAND: {

		int wmId = LOWORD(wParam);
		switch (wmId) {

		case IDM_ABOUT:
			DialogBox(hInst, MAKEINTRESOURCE(IDD_ABOUTBOX), hWnd, About);
			break;
		case IDM_EXIT:
			DestroyWindow(hWnd);
			break;
		case ID_SETTINGS_JETSEAT:
			if (jetseat)
				jetseat->createWindow(hInst);
			break;
		case ID_SETTINGS_FAN:
			fan->createWindow(hInst);
			break;
		case ID_SETTINGS_HIDGUARDIAN:
			hidGuardian->createWindow(hInst);
		default:
			if (HIWORD(wParam) == CBN_SELCHANGE) {
				if (wnd == settings.getDevWnd()) {
					GUID oldDevice = settings.getFfbDevice();
					DWORD vidpid = 0;
					if (oldDevice != GUID_NULL)
						vidpid = getDeviceVidPid(ffdevice);
					settings.setFfbDevice(SendMessage((HWND)lParam, CB_GETCURSEL, 0, 0));
					if (vidpid != 0 && oldDevice != settings.getFfbDevice())
						hidGuardian->removeDevice(LOWORD(vidpid), HIWORD(vidpid), false);
				}
				else if (wnd == settings.getFfbWnd())
					settings.setFfbType(SendMessage((HWND)lParam, CB_GETCURSEL, 0, 0));
			}
			else if (HIWORD(wParam) == BN_CLICKED) {
				bool oldValue = SendMessage((HWND)lParam, BM_GETCHECK, 0, 0) == BST_CHECKED;
				if (wnd == settings.getUse360Wnd())
					settings.setUse360ForDirect(!oldValue);
				else if (wnd == settings.getCarSpecificWnd()) {
					if (!oldValue)
						getCarName();
					settings.setUseCarSpecific(!oldValue, car);
				}
				else if (wnd == settings.getReduceWhenParkedWnd())
					settings.setReduceWhenParked(!oldValue);
				else if (wnd == settings.getUseForceMapWnd())
					settings.setUseForceMap(!oldValue);
				else if (wnd == settings.getUseLatForceWnd())
					settings.setUseLatForce(!oldValue);

				else if (wnd == settings.getRunOnStartupWnd())
					settings.setRunOnStartup(!oldValue);
				else if (wnd == settings.getStartMinimisedWnd())
					settings.setStartMinimised(!oldValue);
				else if (wnd == settings.getDebugWnd()) {
					settings.setDebug(!oldValue);
					if (settings.getDebug()) {
						debugHnd = CreateFileW(settings.getLogPath(), GENERIC_WRITE, FILE_SHARE_READ, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
						int chars = SendMessageW(textWnd, WM_GETTEXTLENGTH, 0, 0);
						wchar_t* buf = new wchar_t[chars + 1], *str = buf;
						SendMessageW(textWnd, WM_GETTEXT, chars + 1, (LPARAM)buf);
						wchar_t* end = StrStrW(str, L"\r\n");
						while (end) {
							*end = '\0';
							debug(str);
							str = end + 2;
							end = StrStrW(str, L"\r\n");
						}
						delete[] buf;
					}
					else if (debugHnd != INVALID_HANDLE_VALUE) {
						CloseHandle(debugHnd);
						debugHnd = INVALID_HANDLE_VALUE;
					}
				}
			}
			return DefWindowProc(hWnd, message, wParam, lParam);
		}
	}
					 break;

	case WM_EDIT_VALUE: {
		if (wnd == settings.getMaxWnd()->value)
			settings.setMaxForce(wParam, wnd);
		else if (wnd == settings.getMinWnd()->value)
			settings.setMinForce(wParam, wnd);
		else if (wnd == settings.getBumpsWnd()->value)
			settings.setBumpsFactor(reinterpret_cast<float&>(wParam), wnd);
		else if (wnd == settings.getDampingWnd()->value)
			settings.setDampingFactor(reinterpret_cast<float&>(wParam), wnd);
		else if (wnd == settings.getSopWnd()->value)
			settings.setSopFactor(reinterpret_cast<float&>(wParam), wnd);
		else if (wnd == settings.getSopOffsetWnd()->value)
			settings.setSopOffset(reinterpret_cast<float&>(wParam), wnd);
		else if (wnd == settings.getPwMaxWnd()->value)
			settings.setPwMax(reinterpret_cast<float&>(wParam), wnd);
		else if (wnd == settings.getPwMinWnd()->value)
			settings.setPwMin(reinterpret_cast<float&>(wParam), wnd);
		else if (wnd == settings.getPwSpMaxWnd()->value)
			settings.setPwSpMax(reinterpret_cast<float&>(wParam), wnd);
		else if (wnd == settings.getPwSpMinWnd()->value)
			settings.setPwSpMin(reinterpret_cast<float&>(wParam), wnd);
		else if (wnd == settings.getDamp0Wnd()->value)
			settings.setDamp0(reinterpret_cast<float&>(wParam), wnd);
		else if (wnd == settings.getDamp1Wnd()->value)
			settings.setDamp1(reinterpret_cast<float&>(wParam), wnd);
		else if (wnd == settings.getDamp2Wnd()->value)
			settings.setDamp2(reinterpret_cast<float&>(wParam), wnd);
		else if (wnd == settings.getDamp3Wnd()->value)
			settings.setDamp3(reinterpret_cast<float&>(wParam), wnd);
		else if (wnd == settings.getDamp4Wnd()->value)
			settings.setDamp4(reinterpret_cast<float&>(wParam), wnd);
		else if (wnd == settings.getDamp5Wnd()->value)
			settings.setDamp5(reinterpret_cast<float&>(wParam), wnd);
		else if (wnd == settings.getDamp6Wnd()->value)
			settings.setDamp6(reinterpret_cast<float&>(wParam), wnd);
		else if (wnd == settings.getDamp7Wnd()->value)
			settings.setDamp7(reinterpret_cast<float&>(wParam), wnd);
		else if (wnd == settings.getslrWnd()->value)
			settings.setslr(reinterpret_cast<float&>(wParam), wnd);
		else if (wnd == settings.getLatForceSatWnd()->value)
			settings.setLatForceSat(reinterpret_cast<float&>(wParam), wnd);
		else if (wnd == settings.getLatForceMaxWnd()->value)
			settings.setLatForceMax(reinterpret_cast<float&>(wParam), wnd);



	}
						break;


	case WM_HSCROLL: {
		if (wnd == settings.getMaxWnd()->trackbar)
			settings.setMaxForce(SendMessage(wnd, TBM_GETPOS, 0, 0), wnd);
		else if (wnd == settings.getMinWnd()->trackbar)
			settings.setMinForce(SendMessage(wnd, TBM_GETPOS, 0, 0), wnd);
		else if (wnd == settings.getBumpsWnd()->trackbar)
			settings.setBumpsFactor((float)SendMessage(wnd, TBM_GETPOS, 0, 0), wnd);
		else if (wnd == settings.getDampingWnd()->trackbar)
			settings.setDampingFactor((float)SendMessage(wnd, TBM_GETPOS, 0, 0), wnd);
		else if (wnd == settings.getSopWnd()->trackbar)
			settings.setSopFactor((float)SendMessage(wnd, TBM_GETPOS, 0, 0), wnd);
		else if (wnd == settings.getSopOffsetWnd()->trackbar)
			settings.setSopOffset((float)SendMessage(wnd, TBM_GETPOS, 0, 0), wnd);
		else if (wnd == settings.getUndersteerWnd()->trackbar)
			settings.setUndersteerFactor((float)SendMessage(wnd, TBM_GETPOS, 0, 0), wnd);
		else if (wnd == settings.getUndersteerOffsetWnd()->trackbar)
			settings.setUndersteerOffset((float)SendMessage(wnd, TBM_GETPOS, 0, 0), wnd);
		else if (wnd == settings.getPwMaxWnd()->trackbar)
			settings.setPwMax((float)SendMessage(wnd, TBM_GETPOS, 0, 0), wnd);
		else if (wnd == settings.getPwMinWnd()->trackbar)
			settings.setPwMin((float)SendMessage(wnd, TBM_GETPOS, 0, 0), wnd);
		else if (wnd == settings.getPwSpMaxWnd()->trackbar)
			settings.setPwSpMax((float)SendMessage(wnd, TBM_GETPOS, 0, 0), wnd);
		else if (wnd == settings.getPwSpMinWnd()->trackbar)
			settings.setPwSpMin((float)SendMessage(wnd, TBM_GETPOS, 0, 0), wnd);
		else if (wnd == settings.getDamp0Wnd()->trackbar)
			settings.setDamp0((float)SendMessage(wnd, TBM_GETPOS, 0, 0), wnd);
		else if (wnd == settings.getDamp1Wnd()->trackbar)
			settings.setDamp1((float)SendMessage(wnd, TBM_GETPOS, 0, 0), wnd);
		else if (wnd == settings.getDamp2Wnd()->trackbar)
			settings.setDamp2((float)SendMessage(wnd, TBM_GETPOS, 0, 0), wnd);
		else if (wnd == settings.getDamp3Wnd()->trackbar)
			settings.setDamp3((float)SendMessage(wnd, TBM_GETPOS, 0, 0), wnd);
		else if (wnd == settings.getDamp4Wnd()->trackbar)
			settings.setDamp4((float)SendMessage(wnd, TBM_GETPOS, 0, 0), wnd);
		else if (wnd == settings.getDamp5Wnd()->trackbar)
			settings.setDamp5((float)SendMessage(wnd, TBM_GETPOS, 0, 0), wnd);
		else if (wnd == settings.getDamp6Wnd()->trackbar)
			settings.setDamp6((float)SendMessage(wnd, TBM_GETPOS, 0, 0), wnd);
		else if (wnd == settings.getDamp7Wnd()->trackbar)
			settings.setDamp7((float)SendMessage(wnd, TBM_GETPOS, 0, 0), wnd);
		else if (wnd == settings.getslrWnd()->trackbar)
			settings.setslr((float)SendMessage(wnd, TBM_GETPOS, 0, 0), wnd);
		else if (wnd == settings.getLatForceSatWnd()->trackbar)
			settings.setLatForceSat((float)SendMessage(wnd, TBM_GETPOS, 0, 0), wnd);
		else if (wnd == settings.getLatForceMaxWnd()->trackbar)
			settings.setLatForceMax((float)SendMessage(wnd, TBM_GETPOS, 0, 0), wnd);


	}
					 break;

	case WM_CTLCOLORSTATIC: {
		SetBkColor((HDC)wParam, RGB(0xff, 0xff, 0xff));
		return (LRESULT)CreateSolidBrush(RGB(0xff, 0xff, 0xff));
	}
							break;

	case WM_PRINTCLIENT: {
		RECT r = { 0 };
		GetClientRect(hWnd, &r);
		FillRect((HDC)wParam, &r, CreateSolidBrush(RGB(0xff, 0xff, 0xff)));
	}
						 break;

	case WM_SIZE: {
		SendMessage(statusWnd, WM_SIZE, wParam, lParam);
		return DefWindowProc(hWnd, message, wParam, lParam);
	}
				  break;

	case WM_POWERBROADCAST: {
		int wmId = LOWORD(wParam);
		switch (wmId) {
		case PBT_APMSUSPEND:
			debug(L"Computer is suspending, release all");
			releaseAll();
			break;
		case PBT_APMRESUMESUSPEND:
			debug(L"Computer is resuming, init all");
			initAll();
			break;
		}
	}
							break;

	case WM_TRAY_ICON: {
		switch (lParam) {
		case WM_LBUTTONUP:
			restore();
			break;
		case WM_RBUTTONUP: {
			HMENU trayMenu = CreatePopupMenu();
			POINT curPoint;
			AppendMenuW(trayMenu, MF_STRING, ID_TRAY_EXIT, L"Exit");
			GetCursorPos(&curPoint);
			SetForegroundWindow(hWnd);
			if (
				TrackPopupMenu(
					trayMenu, TPM_RETURNCMD | TPM_NONOTIFY,
					curPoint.x, curPoint.y, 0, hWnd, NULL
				) == ID_TRAY_EXIT
				)
				PostQuitMessage(0);
			DestroyMenu(trayMenu);
		}
						   break;
		}

	}
					   break;

	case WM_DEVICECHANGE: {
		DEV_BROADCAST_HDR* hdr = (DEV_BROADCAST_HDR*)lParam;
		if (wParam != DBT_DEVICEARRIVAL && wParam != DBT_DEVICEREMOVECOMPLETE)
			return 0;
		if (hdr->dbch_devicetype != DBT_DEVTYP_DEVICEINTERFACE)
			return 0;
		deviceChange();
	}
						  break;

	case WM_SYSCOMMAND: {
		switch (wParam & 0xfff0) {
		case SC_MINIMIZE:
			minimise();
			return 0;
		default:
			return DefWindowProc(hWnd, message, wParam, lParam);
		}
	}
						break;

	case WM_DESTROY: {
		debug(L"Exiting");
		Shell_NotifyIcon(NIM_DELETE, &niData);
		releaseAll();
		if (settings.getUseCarSpecific() && car[0] != 0)
			settings.writeSettingsForCar(car);
		else
			settings.writeGenericSettings();
		settings.writeRegSettings();
		hidGuardian->stop(GetCurrentProcessId());
		if (debugHnd != INVALID_HANDLE_VALUE)
			CloseHandle(debugHnd);
		CloseHandle(globalMutex);
		exit(0);
	}
					 break;

	default:
		return DefWindowProc(hWnd, message, wParam, lParam);
	}

	return 0;
}

INT_PTR CALLBACK About(HWND hDlg, UINT message, WPARAM wParam, LPARAM lParam) {

	UNREFERENCED_PARAMETER(lParam);

	switch (message) {

	case WM_INITDIALOG:
		return (INT_PTR)TRUE;

	case WM_COMMAND:
		if (LOWORD(wParam) == IDOK || LOWORD(wParam) == IDCANCEL) {
			EndDialog(hDlg, LOWORD(wParam));
			return (INT_PTR)TRUE;
		}
		break;
	}

	return (INT_PTR)FALSE;

}

void text(wchar_t* fmt, ...) {

	va_list argp;
	wchar_t msg[512];
	va_start(argp, fmt);

	StringCbVPrintf(msg, sizeof(msg) - 2 * sizeof(wchar_t), fmt, argp);
	va_end(argp);
	StringCbCat(msg, sizeof(msg), L"\r\n");

	//SendMessage(textWnd, WM_SETFONT, (WPARAM)(HFONT)GetStockObject(ANSI_VAR_FONT), MAKELPARAM(FALSE, 0));

	SendMessage(textWnd, EM_SETSEL, 0, -1);
	SendMessage(textWnd, EM_SETSEL, -1, 1);
	SendMessage(textWnd, EM_REPLACESEL, 0, (LPARAM)msg);
	SendMessage(textWnd, EM_SCROLLCARET, 0, 0);

	debug(msg);

}

void text(wchar_t* fmt, char* charstr) {

	int len = strlen(charstr) + 1;
	wchar_t* wstr = new wchar_t[len];
	mbstowcs_s(nullptr, wstr, len, charstr, len);
	text(fmt, wstr);
	delete[] wstr;

}

void debug(wchar_t* msg) {

	if (!settings.getDebug())
		return;

	DWORD written;
	wchar_t buf[512];
	SYSTEMTIME lt;

	GetLocalTime(&lt);
	StringCbPrintfW(
		buf, sizeof(buf), L"%d-%02d-%02d %02d:%02d:%02d.%03d ",
		lt.wYear, lt.wMonth, lt.wDay, lt.wHour, lt.wMinute, lt.wSecond, lt.wMilliseconds
	);

	StringCbCat(buf, sizeof(buf), msg);
	StringCbCat(buf, sizeof(buf), L"\r\n");

	if (!wcscmp(msg, debugLastMsg)) {
		debugRepeat++;
		return;
	}
	else if (debugRepeat) {
		wchar_t rm[256];
		StringCbPrintfW(rm, sizeof(rm), L"-- Last message repeated %d times --\r\n", debugRepeat);
		WriteFile(debugHnd, rm, wcslen(rm) * sizeof(wchar_t), &written, NULL);
		debugRepeat = 0;
	}

	StringCbCopy(debugLastMsg, sizeof(debugLastMsg), msg);
	WriteFile(debugHnd, buf, wcslen(buf) * sizeof(wchar_t), &written, NULL);

}

template <typename... T>
void debug(wchar_t* fmt, T... args) {

	if (!settings.getDebug())
		return;

	wchar_t msg[512];
	StringCbPrintf(msg, sizeof(msg), fmt, args...);
	debug(msg);

}

void setCarStatus(char* carStr) {

	if (!carStr || carStr[0] == 0) {
		SendMessage(statusWnd, SB_SETTEXT, STATUS_CAR_PART, LPARAM(L"Car: generic"));
		return;
	}

	int len = strlen(carStr) + 1;
	wchar_t* wstr = new wchar_t[len + 5];
	lstrcpy(wstr, L"Car: ");
	mbstowcs_s(nullptr, wstr + 5, len, carStr, len);
	SendMessage(statusWnd, SB_SETTEXT, STATUS_CAR_PART, LPARAM(wstr));
	delete[] wstr;

}

void setConnectedStatus(bool connected) {

	SendMessage(
		statusWnd, SB_SETTEXT, STATUS_CONNECTED_PART,
		LPARAM(connected ? L"iRacing connected" : L"iRacing disconnected")
	);

}

void setOnTrackStatus(bool onTrack) {

	SendMessage(
		statusWnd, SB_SETTEXT, STATUS_ONTRACK_PART,
		LPARAM(onTrack ? L"On track" : L"Not on track")
	);

	if (!onTrack && deviceChangePending) {
		debug(L"Processing deferred device change notification");
		deviceChange();
	}

}

void setLogiWheelRange(WORD prodId) {

	if (prodId == G25PID || prodId == DFGTPID || prodId == G27PID) {

		GUID hidGuid;
		HidD_GetHidGuid(&hidGuid);

		text(L"DFGT/G25/G27 detected, setting range using raw HID");

		HANDLE devInfoSet = SetupDiGetClassDevsW(&hidGuid, NULL, NULL, DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
		if (devInfoSet == INVALID_HANDLE_VALUE) {
			text(L"LogiWheel: Error enumerating HID devices");
			return;
		}

		SP_DEVICE_INTERFACE_DATA intfData;
		SP_DEVICE_INTERFACE_DETAIL_DATA* intfDetail;
		DWORD idx = 0;
		DWORD error = 0;
		DWORD size;

		while (true) {

			intfData.cbSize = sizeof(SP_DEVICE_INTERFACE_DATA);

			if (!SetupDiEnumDeviceInterfaces(devInfoSet, NULL, &hidGuid, idx++, &intfData)) {
				if (GetLastError() == ERROR_NO_MORE_ITEMS)
					break;
				continue;
			}

			if (!SetupDiGetDeviceInterfaceDetailW(devInfoSet, &intfData, NULL, 0, &size, NULL))
				if (GetLastError() != ERROR_INSUFFICIENT_BUFFER) {
					text(L"LogiWheel: Error getting intf detail");
					continue;
				}

			intfDetail = (SP_DEVICE_INTERFACE_DETAIL_DATA*)malloc(size);
			intfDetail->cbSize = sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA);

			if (!SetupDiGetDeviceInterfaceDetailW(devInfoSet, &intfData, intfDetail, size, NULL, NULL)) {
				free(intfDetail);
				continue;
			}

			if (
				wcsstr(intfDetail->DevicePath, G25PATH) != NULL ||
				wcsstr(intfDetail->DevicePath, DFGTPATH) != NULL ||
				wcsstr(intfDetail->DevicePath, G27PATH) != NULL
				) {

				HANDLE file = CreateFileW(
					intfDetail->DevicePath,
					GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
					NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL
				);

				if (file == INVALID_HANDLE_VALUE) {
					text(L"LogiWheel: Failed to open HID device");
					free(intfDetail);
					SetupDiDestroyDeviceInfoList(devInfoSet);
					return;
				}

				DWORD written;

				if (!WriteFile(file, LOGI_WHEEL_HID_CMD, LOGI_WHEEL_HID_CMD_LEN, &written, NULL))
					text(L"LogiWheel: Failed to write to HID device");
				else
					text(L"LogiWheel: Range set to 900 deg via raw HID");

				CloseHandle(file);
				free(intfDetail);
				SetupDiDestroyDeviceInfoList(devInfoSet);
				return;

			}

			free(intfDetail);

		}

		text(L"Failed to locate Logitech wheel HID device, can't set range");
		SetupDiDestroyDeviceInfoList(devInfoSet);
		return;

	}

	text(L"Attempting to set range via LGS");

	UINT msgId = RegisterWindowMessage(L"LGS_Msg_SetOperatingRange");
	if (!msgId) {
		text(L"Failed to register LGS window message, can't set range..");
		return;
	}

	HWND LGSmsgHandler =
		FindWindowW(
			L"LCore_MessageHandler_{C464822E-04D1-4447-B918-6D5EB33E0E5D}",
			NULL
		);

	if (LGSmsgHandler == NULL) {
		text(L"Failed to locate LGS msg handler, can't set range..");
		return;
	}

	SendMessageW(LGSmsgHandler, msgId, prodId, 900);
	text(L"Range of Logitech wheel set to 900 deg via LGS");

}

BOOL CALLBACK EnumFFDevicesCallback(LPCDIDEVICEINSTANCE diDevInst, VOID * wnd) {

	UNREFERENCED_PARAMETER(wnd);

	if (lstrcmp(diDevInst->tszProductName, L"vJoy Device") == 0)
		return true;

	settings.addFfbDevice(diDevInst->guidInstance, diDevInst->tszProductName);
	debug(L"Adding DI device: %s", diDevInst->tszProductName);

	return true;

}

BOOL CALLBACK EnumObjectCallback(const LPCDIDEVICEOBJECTINSTANCE inst, VOID * dw) {

	UNREFERENCED_PARAMETER(inst);

	(*(int*)dw)++;
	return DIENUM_CONTINUE;

}

void enumDirectInput() {

	settings.clearFfbDevices();

	if (
		FAILED(
			DirectInput8Create(
				GetModuleHandle(nullptr), DIRECTINPUT_VERSION, IID_IDirectInput8,
				(VOID * *)& pDI, nullptr
			)
		)
		) {
		text(L"Failed to initialise DirectInput");
		return;
	}

	pDI->EnumDevices(
		DI8DEVCLASS_GAMECTRL, EnumFFDevicesCallback, settings.getDevWnd(),
		DIEDFL_ATTACHEDONLY | DIEDFL_FORCEFEEDBACK
	);

}

void initDirectInput() {

	DIDEVICEINSTANCE di;
	HRESULT hr;
	HRESULT hrd;
	HRESULT hrf;

	numButtons = numPov = 0;
	di.dwSize = sizeof(DIDEVICEINSTANCE);

	if (ffdevice && effect && ffdevice->GetDeviceInfo(&di) >= 0 && di.guidInstance == settings.getFfbDevice())
		return;

	releaseDirectInput();

	if (
		FAILED(
			DirectInput8Create(
				GetModuleHandle(nullptr), DIRECTINPUT_VERSION, IID_IDirectInput8,
				(VOID * *)& pDI, nullptr
			)
		)
		) {
		text(L"Failed to initialise DirectInput");
		return;
	}

	if (FAILED(pDI->CreateDevice(settings.getFfbDevice(), &ffdevice, nullptr))) {
		text(L"Failed to create DI device");
		text(L"Is it connected and powered on?");
		return;
	}
	if (FAILED(ffdevice->SetDataFormat(&c_dfDIJoystick))) {
		text(L"Failed to set DI device DataFormat!");
		return;
	}
	if (FAILED(ffdevice->SetCooperativeLevel(mainWnd, DISCL_EXCLUSIVE | DISCL_BACKGROUND))) {
		text(L"Failed to set DI device CooperativeLevel!");
		return;
	}

	if (FAILED(ffdevice->GetDeviceInfo(&di))) {
		text(L"Failed to get info for DI device!");
		return;
	}

	if (FAILED(ffdevice->EnumObjects(EnumObjectCallback, (VOID*)& numButtons, DIDFT_BUTTON))) {
		text(L"Failed to enumerate DI device buttons");
		return;
	}

	if (FAILED(ffdevice->EnumObjects(EnumObjectCallback, (VOID*)& numPov, DIDFT_POV))) {
		text(L"Failed to enumerate DI device povs");
		return;
	}

	if (FAILED(ffdevice->SetEventNotification(wheelEvent))) {
		text(L"Failed to set event notification on DI device");
		return;
	}

	DWORD vidpid = getDeviceVidPid(ffdevice);
	if (LOWORD(vidpid) == 0x046d) {
		logiWheel = true;
		setLogiWheelRange(HIWORD(vidpid));
	}
	else
		logiWheel = false;

	if (FAILED(ffdevice->Acquire())) {
		text(L"Failed to acquire DI device");
		return;
	}

	text(L"Acquired DI device with %d buttons and %d POV", numButtons, numPov);

	EnterCriticalSection(&effectCrit);


	if (FAILED(ffdevice->CreateEffect(GUID_Damper, &dieffdamp, &effectdamp, nullptr))) {
		text(L"Failed to create init damper effect");
		LeaveCriticalSection(&effectCrit);
		return;
	}

	if (FAILED(ffdevice->CreateEffect(GUID_Friction, &diefffri, &effectfri, nullptr))) {
		text(L"Failed to create init friction effect");
		LeaveCriticalSection(&effectCrit);
		return;
	}

	if (FAILED(ffdevice->CreateEffect(GUID_Sine, &dieff, &effect, nullptr))) {
		text(L"Failed to create sine periodic effect");
		LeaveCriticalSection(&effectCrit);
		return;
	}


	if (!effect) {
		text(L"Effect creation failed");
		LeaveCriticalSection(&effectCrit);
		return;
	}

	hr = effect->SetParameters(&dieff, DIEP_TYPESPECIFICPARAMS | DIEP_START);
	if (hr == DIERR_NOTINITIALIZED || hr == DIERR_INPUTLOST || hr == DIERR_INCOMPLETEEFFECT || hr == DIERR_INVALIDPARAM)
		text(L"Error setting parameters of DIEFFECT: %d", hr);

	hrd = effectdamp->SetParameters(&dieffdamp, DIEP_TYPESPECIFICPARAMS | DIEP_START);
	if (hrd == DIERR_NOTINITIALIZED || hrd == DIERR_INPUTLOST || hrd == DIERR_INCOMPLETEEFFECT || hrd == DIERR_INVALIDPARAM)
		text(L"Error setting init parameters of damp DIEFFECT: %d", hrd);

	hrf = effectfri->SetParameters(&diefffri, DIEP_TYPESPECIFICPARAMS | DIEP_START);
	if (hrf == DIERR_NOTINITIALIZED || hrf == DIERR_INPUTLOST || hrf == DIERR_INCOMPLETEEFFECT || hrf == DIERR_INVALIDPARAM)
		text(L"Error setting init parameters of damp DIEFFECT: %d", hrf);





	LeaveCriticalSection(&effectCrit);

	if (vidpid != 0)
		hidGuardian->setDevice(LOWORD(vidpid), HIWORD(vidpid));

}

void releaseDirectInput() {

	if (effect) {
		setFFB(0);
		EnterCriticalSection(&effectCrit);
		effect->Stop();
		effect->Release();
		effect = nullptr;
		LeaveCriticalSection(&effectCrit);
	}
	if (effectdamp) {
		setFFB(0);
		EnterCriticalSection(&effectCrit);
		effectdamp->Stop();
		effectdamp->Release();
		effectdamp = nullptr;
		LeaveCriticalSection(&effectCrit);
	}
	if (effectfri) {
		setFFB(0);
		EnterCriticalSection(&effectCrit);
		effectfri->Stop();
		effectfri->Release();
		effectfri = nullptr;
		LeaveCriticalSection(&effectCrit);
	}
	if (ffdevice) {
		ffdevice->Unacquire();
		ffdevice->Release();
		ffdevice = nullptr;
	}
	if (pDI) {
		pDI->Release();
		pDI = nullptr;
	}

}

void reacquireDIDevice() {

	if (ffdevice == nullptr) {
		debug(L"!! ffdevice was null during reacquire !!");
		return;
	}

	HRESULT hr;
	HRESULT hrd;
	HRESULT hrf;

	ffdevice->Unacquire();
	ffdevice->Acquire();

	EnterCriticalSection(&effectCrit);

	if (effect == nullptr) {
		if (FAILED(ffdevice->CreateEffect(GUID_Sine, &dieff, &effect, nullptr))) {
			text(L"Failed to create periodic effect during reacquire");
			LeaveCriticalSection(&effectCrit);
			return;
		}
	}

	hr = effect->SetParameters(&dieff, DIEP_TYPESPECIFICPARAMS | DIEP_START);
	if (hr == DIERR_NOTINITIALIZED || hr == DIERR_INPUTLOST || hr == DIERR_INCOMPLETEEFFECT || hr == DIERR_INVALIDPARAM)
		text(L"Error setting parameters of DIEFFECT during reacquire: 0x%x", hr);


	if (effectdamp == nullptr) {
		if (FAILED(ffdevice->CreateEffect(GUID_Damper, &dieffdamp, &effectdamp, nullptr))) {
			text(L"Failed to create damp effect during reacquire");
			LeaveCriticalSection(&effectCrit);
			return;
		}
	}

	hrd = effectdamp->SetParameters(&dieffdamp, DIEP_TYPESPECIFICPARAMS | DIEP_START);
	if (hrd == DIERR_NOTINITIALIZED || hrd == DIERR_INPUTLOST || hrd == DIERR_INCOMPLETEEFFECT || hrd == DIERR_INVALIDPARAM)
		text(L"Error setting parameters of DIEFFECT during reacquire: 0x%x", hrd);


	if (effectfri == nullptr) {
		if (FAILED(ffdevice->CreateEffect(GUID_Friction, &diefffri, &effectfri, nullptr))) {
			text(L"Failed to create friction effect during reacquire");
			LeaveCriticalSection(&effectCrit);
			return;
		}
	}

	hrf = effectfri->SetParameters(&diefffri, DIEP_TYPESPECIFICPARAMS | DIEP_START);
	if (hrf == DIERR_NOTINITIALIZED || hrf == DIERR_INPUTLOST || hrf == DIERR_INCOMPLETEEFFECT || hrf == DIERR_INVALIDPARAM)
		text(L"Error setting parameters of DIEFFECT during reacquire: 0x%x", hrf);

	LeaveCriticalSection(&effectCrit);


}

inline void sleepSpinUntil(PLARGE_INTEGER base, UINT sleep, UINT offset) {

	LARGE_INTEGER time;
	LONGLONG until = base->QuadPart + (offset * freq.QuadPart) / 1000000;

	std::this_thread::sleep_for(std::chrono::microseconds(sleep));
	do {

		QueryPerformanceCounter(&time);
	} while (time.QuadPart < until);

}

inline int scaleTorque(float t) {

	return (int)(t * settings.getScaleFactor());

}

inline void setFFB(int mag) {

	if (!effect)
		return;

	if (mag <= -IR_MAX) {
		mag = -IR_MAX;
		clippedSamples++;
	}
	else if (mag >= IR_MAX) {
		mag = IR_MAX;
		clippedSamples++;
	}

	samples++;
	int minForce = settings.getMinForce();

	if (stopped && settings.getReduceWhenParked())
		mag /= 1;// 4;
	//else if (minForce) {
	//	if (mag > 0 && mag < minForce)
	//		mag = minForce;
	//	else if (mag < 0 && mag > -minForce)
	//		mag = -minForce;
	//}

	ffbMag = mag;

}

bool initVJD() {

	WORD verDll, verDrv;
	int maxVjDev;
	VjdStat vjdStatus = VJD_STAT_UNKN;

	if (!vJoyEnabled()) {
		text(L"vJoy not enabled!");
		return false;
	}
	else if (!DriverMatch(&verDll, &verDrv)) {
		text(L"vJoy driver version %04x != required version %04x!", verDrv, verDll);
		// return false;
	}
	else
		text(L"vJoy driver version %04x init OK", verDrv);

	vjDev = 1;

	if (!GetvJoyMaxDevices(&maxVjDev)) {
		text(L"Failed to determine max number of vJoy devices");
		return false;
	}

	while (vjDev <= maxVjDev) {

		vjdStatus = GetVJDStatus(vjDev);

		if (vjdStatus == VJD_STAT_BUSY || vjdStatus == VJD_STAT_MISS)
			goto NEXT;
		if (!GetVJDAxisExist(vjDev, HID_USAGE_X))
			goto NEXT;
		if (!IsDeviceFfb(vjDev))
			goto NEXT;
		if (
			!IsDeviceFfbEffect(vjDev, HID_USAGE_CONST) ||
			!IsDeviceFfbEffect(vjDev, HID_USAGE_SINE) ||
			!IsDeviceFfbEffect(vjDev, HID_USAGE_DMPR) ||
			!IsDeviceFfbEffect(vjDev, HID_USAGE_FRIC) ||
			!IsDeviceFfbEffect(vjDev, HID_USAGE_SPRNG)
			) {
			text(L"vjDev %d: Not all required FFB effects are enabled", vjDev);
			text(L"Enable all FFB effects to use this device");
			goto NEXT;
		}
		break;

	NEXT:
		vjDev++;

	}

	if (vjDev > maxVjDev) {
		text(L"Failed to find suitable vJoy device!");
		text(L"Create a device with an X axis and all FFB effects enabled");
		return false;
	}

	memset(&ffbPacket, 0, sizeof(ffbPacket));

	if (vjdStatus == VJD_STAT_OWN) {
		RelinquishVJD(vjDev);
		vjdStatus = GetVJDStatus(vjDev);
	}
	if (vjdStatus == VJD_STAT_FREE) {
		if (!AcquireVJD(vjDev, ffbEvent, &ffbPacket)) {
			text(L"Failed to acquire vJoy device %d!", vjDev);
			return false;
		}
	}
	else {
		text(L"ERROR: vJoy device %d status is %d", vjDev, vjdStatus);
		return false;
	}

	vjButtons = GetVJDButtonNumber(vjDev);
	vjPov = GetVJDContPovNumber(vjDev);
	vjPov += GetVJDDiscPovNumber(vjDev);

	text(L"Acquired vJoy device %d", vjDev);
	ResetVJD(vjDev);

	return true;

}

void initAll() {

	initVJD();
	initDirectInput();

}

void releaseAll() {

	releaseDirectInput();

	if (fan)
		fan->setSpeed(0);

	RelinquishVJD(vjDev);

	irsdk_shutdown();

}