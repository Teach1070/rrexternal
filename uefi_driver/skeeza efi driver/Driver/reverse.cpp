// Verified & Archived by NewReality Community: https://discord.gg/newreality
#pragma message("NewReality Source Archive: discord.gg/newreality")
﻿#include "reverse.h"
#include "Driver.h"
#include "config.h"
#include "Protect.h"

#include "d3d9_x.h"
#include "xor.hpp"
#include <dwmapi.h>
#include <vector>
#include "offsets.h"

#include "keybind.h"
#include "virus.h"

#include "Auth/auth.hpp"
#include "Auth/colors.hpp"
// [NewReality] discord.gg/newreality

static const char* linesMode[] =
{
	"Bottom",
	"Middle",
	"Top"
};
int playernum;
bool laggy;
bool right;
bool playercount;
int newfov;
float gamefov;
bool dmr = true;
bool bullettp = false;
bool fovcircle = true;
bool ShowMenu = false;
bool Streamproof = false;
bool Esp = true;
bool nobloom;
bool Esp_box = true;
bool threedbox = false;
bool cornerbox = false;
bool Esp_info = true;
bool Esp_line = true;
bool Esp_Skeleton = false;
bool Aimbot = true;
bool Aimbott = false;
bool memoryaim = false;
bool debug = false;
bool skeleton;
bool aimatdown;
bool speedhack = false;
bool aimbotprediction;
int lineMode;
ImFont* m_pFont;
float smooth = 1;
float smoothfar = 1;
int faraimbot = 50;
static int VisDist = 300;
float radarx = 50;
float radary = 700;
int AimFOV = 235;
bool radar;

float radar_position_x = 158.f;
float radar_position_y = 170.f;
float radar_size = 200.f;
bool radar_show_line_of_sight = true;
bool radar_show_local_player = true;
bool radar_include_players = true;
bool radar_include_items = false;
bool radar_show_distance = true;
static int radarrange = 270.f;

namespace radar_style {
	bool circle = false;
	bool rectangle = true;
}
namespace radar_text_mode {
	bool outlined = true;
	bool background = false;
}

static int aimkey;
static int hitbox;
static int aimkeypos = 3;
static int hitboxpos = 0;

DWORD_PTR Uworld;
DWORD_PTR LocalPawn;
DWORD_PTR PlayerState;
DWORD_PTR Localplayer;
DWORD_PTR Rootcomp;
DWORD_PTR PlayerController;
DWORD_PTR Persistentlevel;
uintptr_t PlayerCameraManager;
Vector3 localactorpos;

uint64_t TargetPawn;
int localplayerID;

RECT GameRect = { NULL };
D3DPRESENT_PARAMETERS d3dpp;

DWORD ScreenCenterX;
DWORD ScreenCenterY;

static void xCreateWindow();
static void xInitD3d();
static void xMainLoop();
static void xShutdown();
static LRESULT CALLBACK WinProc(HWND hWnd, UINT Message, WPARAM wParam, LPARAM lParam);
extern LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

static HWND Window = NULL;
IDirect3D9Ex* p_Object = NULL;
static LPDIRECT3DDEVICE9 D3dDevice = NULL;
static LPDIRECT3DVERTEXBUFFER9 TriBuf = NULL;

bool filledboxes;

//color
float notvisble[4]{ 255, 255, 255, 255 };
float visble[4]{ 255, 255, 255, 255 };
float fov[4]{ 255, 255, 255, 255 };






void catevent(DWORD x, DWORD y)
{
	INPUT inputLOL = { 1 };
	inputLOL.type = INPUT_MOUSE;
	inputLOL.mi.dwFlags = TOUCHEVENTF_MOVE | MOUSEEVENTF_VIRTUALDESK;
	inputLOL.mi.dx = x;
	inputLOL.mi.dy = y;
	SendInput(1, &inputLOL, sizeof(inputLOL));
}
//

DWORD Menuthread(LPVOID in)
{
	while (1)
	{
		if (GetAsyncKeyState(VK_F1) & 1) {
			ShowMenu = !ShowMenu;
		}
		Sleep(2);
	}
}

FTransform GetBoneIndex(DWORD_PTR mesh, int index)
{
	DWORD_PTR bonearray;
	bonearray = Driver::read<DWORD_PTR>(processID, mesh + OFFSETS::BoneArray);

	if (bonearray == NULL)
	{
		bonearray = Driver::read<DWORD_PTR>(processID, mesh + OFFSETS::BoneArray + 0x10);  //(mesh + 0x5e8) + 0x5a));
	}
	return Driver::read<FTransform>(processID, bonearray + (index * 0x60));
}
Vector3 GetBoneWithRotation(DWORD_PTR mesh, int id)
{
	FTransform bone = GetBoneIndex(mesh, id);
	FTransform ComponentToWorld = Driver::read<FTransform>(processID, mesh + OFFSETS::ComponetToWorld);

	D3DMATRIX Matrix;
	Matrix = MatrixMultiplication(bone.ToMatrixWithScale(), ComponentToWorld.ToMatrixWithScale());

	return Vector3(Matrix._41, Matrix._42, Matrix._43);
}

D3DXMATRIX Matrix(Vector3 rot, Vector3 origin = Vector3(0, 0, 0))
{
	float radPitch = (rot.x * float(M_PI) / 180.f);
	float radYaw = (rot.y * float(M_PI) / 180.f);
	float radRoll = (rot.z * float(M_PI) / 180.f);

	float SP = sinf(radPitch);
	float CP = cosf(radPitch);
	float SY = sinf(radYaw);
	float CY = cosf(radYaw);
	float SR = sinf(radRoll);
	float CR = cosf(radRoll);

	D3DMATRIX matrix;
	matrix.m[0][0] = CP * CY;
	matrix.m[0][1] = CP * SY;
	matrix.m[0][2] = SP;
	matrix.m[0][3] = 0.f;

	matrix.m[1][0] = SR * SP * CY - CR * SY;
	matrix.m[1][1] = SR * SP * SY + CR * CY;
	matrix.m[1][2] = -SR * CP;
	matrix.m[1][3] = 0.f;

	matrix.m[2][0] = -(CR * SP * CY + SR * SY);
	matrix.m[2][1] = CY * SR - CR * SP * SY;
	matrix.m[2][2] = CR * CP;
	matrix.m[2][3] = 0.f;

	matrix.m[3][0] = origin.x;
	matrix.m[3][1] = origin.y;
	matrix.m[3][2] = origin.z;
	matrix.m[3][3] = 1.f;

	return matrix;
}

double __fastcall Atan2(double a1, double a2)
{
	double result; // xmm0_8

	result = 0.0;
	if (a2 != 0.0 || a1 != 0.0)
		return atan2(a1, a2);
	return result;
}
double __fastcall FMod(double a1, double a2)
{
	if (fabs(a2) > 0.00000001)
		return fmod(a1, a2);
	else
		return 0.0;
}

double ClampAxis(double Angle)
{
	// returns Angle in the range (-360,360)
	Angle = FMod(Angle, (double)360.0);

	if (Angle < (double)0.0)
	{
		// shift to [0,360) range
		Angle += (double)360.0;
	}

	return Angle;
}

double NormalizeAxis(double Angle)
{
	// returns Angle in the range [0,360)
	Angle = ClampAxis(Angle);

	if (Angle > (double)180.0)
	{
		// shift to (-180,180]
		Angle -= (double)360.0;
	}

	return Angle;
}


FRotator Rotator(FQuat* F)
{
	const double SingularityTest = F->z * F->x - F->w * F->y;
	const double YawY = 2.f * (F->w * F->z + F->x * F->y);
	const double YawX = (1.f - 2.f * ((F->y * F->y) + (F->z * F->z)));

	const double SINGULARITY_THRESHOLD = 0.4999995f;
	const double RAD_TO_DEG = 57.295776;
	double Pitch, Yaw, Roll;

	if (SingularityTest < -SINGULARITY_THRESHOLD)
	{
		Pitch = -90.f;
		Yaw = (Atan2(YawY, YawX) * RAD_TO_DEG);
		Roll = NormalizeAxis(-Yaw - (2.f * Atan2(F->x, F->w) * RAD_TO_DEG));
	}
	else if (SingularityTest > SINGULARITY_THRESHOLD)
	{
		Pitch = 90.f;
		Yaw = (Atan2(YawY, YawX) * RAD_TO_DEG);
		Roll = NormalizeAxis(Yaw - (2.f * Atan2(F->x, F->w) * RAD_TO_DEG));
	}
	else
	{
		Pitch = (asin(2.f * SingularityTest) * RAD_TO_DEG);
		Yaw = (Atan2(YawY, YawX) * RAD_TO_DEG);
		Roll = (Atan2(-2.f * (F->w * F->x + F->y * F->z), (1.f - 2.f * ((F->x * F->x) + (F->y * F->y)))) * RAD_TO_DEG);
	}

	FRotator RotatorFromQuat = FRotator{ Pitch, Yaw, Roll };
	return RotatorFromQuat;
}
struct CamewaDescwipsion
{
	float FieldOfView;
	Vector3 Rotation;
	Vector3 Location;
};
CamewaDescwipsion UndetectedCamera(__int64 a1)
{
	CamewaDescwipsion VirtualCamera;
	__int64 ViewStates;
	__int64 ViewState;

	ViewStates = Driver::read<__int64>(processID, Localplayer + 0xD0);
	ViewState = Driver::read<__int64>(processID, ViewStates + 8);

	VirtualCamera.FieldOfView = Driver::read<float>(processID, PlayerController + 0x38C) * 90.f;

	VirtualCamera.Rotation.x = Driver::read<double>(processID, ViewState + 0x9C0);
	//VirtualCamera.Rotation.y = read<double>(a1 + 0x148);
	__int64 ViewportClient = Driver::read<__int64>(processID, Localplayer + 0x78);//UGameViewportClient	World
	if (!ViewportClient) return VirtualCamera;
	__int64 AudioDevice = Driver::read<__int64>(processID, ViewportClient + 0x98);//ULiveEditLargeNetworkMessageChannel	ReceiveBufferMaxBytes
	if (!AudioDevice) return VirtualCamera;
	__int64 FListener = Driver::read<__int64>(processID, AudioDevice + 0x1E0);//Utask_VerseArchetypes_sniper_ai$LookAtThreat_L_Nfort__threat__info_R	$AsyncResult_6
	if (!FListener) return VirtualCamera;
	FQuat Listener = Driver::read<FQuat>(processID, FListener);
	VirtualCamera.Rotation.y = Rotator(&Listener).Yaw;

	VirtualCamera.Location = Driver::read<Vector3>(processID, Driver::read<uintptr_t>(processID, Uworld + 0x110));
	return VirtualCamera;
}


Vector3 ProjectWorldToScreen(Vector3 WorldLocation)
{
	CamewaDescwipsion vCamera = UndetectedCamera(Rootcomp);
	vCamera.Rotation.x = (asin(vCamera.Rotation.x)) * (180.0 / M_PI);



	D3DMATRIX tempMatrix = Matrix(vCamera.Rotation);


	Vector3 vAxisX = Vector3(tempMatrix.m[0][0], tempMatrix.m[0][1], tempMatrix.m[0][2]);
	Vector3 vAxisY = Vector3(tempMatrix.m[1][0], tempMatrix.m[1][1], tempMatrix.m[1][2]);
	Vector3 vAxisZ = Vector3(tempMatrix.m[2][0], tempMatrix.m[2][1], tempMatrix.m[2][2]);

	Vector3 vDelta = WorldLocation - vCamera.Location;
	Vector3 vTransformed = Vector3(vDelta.Dot(vAxisY), vDelta.Dot(vAxisZ), vDelta.Dot(vAxisX));

	if (vTransformed.z < 1.f)
		vTransformed.z = 1.f;

	return Vector3((Width / 2.0f) + vTransformed.x * (((Width / 2.0f) / tanf(vCamera.FieldOfView * (float)M_PI / 360.f))) / vTransformed.z, (Height / 2.0f) - vTransformed.y * (((Width / 2.0f) / tanf(vCamera.FieldOfView * (float)M_PI / 360.f))) / vTransformed.z, 0);
}



void DrawStrokeText(int x, int y, const char* str)
{
	ImFont a;
	std::string utf_8_1 = std::string(str);
	std::string utf_8_2 = string_To_UTF8(utf_8_1);

	ImGui::GetOverlayDrawList()->AddText(ImVec2(x, y - 1), ImGui::ColorConvertFloat4ToU32(ImVec4(1 / 255.0, 1 / 255.0, 1 / 255.0, 255 / 255.0)), utf_8_2.c_str());
	ImGui::GetOverlayDrawList()->AddText(ImVec2(x, y + 1), ImGui::ColorConvertFloat4ToU32(ImVec4(1 / 255.0, 1 / 255.0, 1 / 255.0, 255 / 255.0)), utf_8_2.c_str());
	ImGui::GetOverlayDrawList()->AddText(ImVec2(x - 1, y), ImGui::ColorConvertFloat4ToU32(ImVec4(1 / 255.0, 1 / 255.0, 1 / 255.0, 255 / 255.0)), utf_8_2.c_str());
	ImGui::GetOverlayDrawList()->AddText(ImVec2(x + 1, y), ImGui::ColorConvertFloat4ToU32(ImVec4(1 / 255.0, 1 / 255.0, 1 / 255.0, 255 / 255.0)), utf_8_2.c_str());
	ImGui::GetOverlayDrawList()->AddText(ImVec2(x, y), ImGui::ColorConvertFloat4ToU32(ImVec4(255, 255, 255, 255)), utf_8_2.c_str());
}

float DrawOutlinedText(ImFont* pFont, const std::string& text, const ImVec2& pos, float size, ImU32 color, bool center)
{
	std::stringstream stream(text);
	std::string line;

	float y = 0.0f;
	int i = 0;

	while (std::getline(stream, line))
	{
		ImVec2 textSize = pFont->CalcTextSizeA(size, FLT_MAX, 0.0f, line.c_str());

		if (center)
		{
			ImGui::GetOverlayDrawList()->AddText(pFont, size, ImVec2((pos.x - textSize.x / 2.0f) + 1, (pos.y + textSize.y * i) + 1), ImGui::GetColorU32(ImVec4(0, 2, 84, 179)), line.c_str());
			ImGui::GetOverlayDrawList()->AddText(pFont, size, ImVec2((pos.x - textSize.x / 2.0f) - 1, (pos.y + textSize.y * i) - 1), ImGui::GetColorU32(ImVec4(0, 2, 84, 179)), line.c_str());
			ImGui::GetOverlayDrawList()->AddText(pFont, size, ImVec2((pos.x - textSize.x / 2.0f) + 1, (pos.y + textSize.y * i) - 1), ImGui::GetColorU32(ImVec4(0, 2, 84, 179)), line.c_str());
			ImGui::GetOverlayDrawList()->AddText(pFont, size, ImVec2((pos.x - textSize.x / 2.0f) - 1, (pos.y + textSize.y * i) + 1), ImGui::GetColorU32(ImVec4(0, 2, 84, 179)), line.c_str());

			ImGui::GetOverlayDrawList()->AddText(pFont, size, ImVec2(pos.x - textSize.x / 2.0f, pos.y + textSize.y * i), ImGui::GetColorU32(color), line.c_str());
		}
		else
		{
			ImGui::GetOverlayDrawList()->AddText(pFont, size, ImVec2((pos.x) + 1, (pos.y + textSize.y * i) + 1), ImGui::GetColorU32(ImVec4(0, 2, 84, 179)), line.c_str());
			ImGui::GetOverlayDrawList()->AddText(pFont, size, ImVec2((pos.x) - 1, (pos.y + textSize.y * i) - 1), ImGui::GetColorU32(ImVec4(0, 2, 84, 179)), line.c_str());
			ImGui::GetOverlayDrawList()->AddText(pFont, size, ImVec2((pos.x) + 1, (pos.y + textSize.y * i) - 1), ImGui::GetColorU32(ImVec4(0, 2, 84, 179)), line.c_str());
			ImGui::GetOverlayDrawList()->AddText(pFont, size, ImVec2((pos.x) - 1, (pos.y + textSize.y * i) + 1), ImGui::GetColorU32(ImVec4(0, 2, 84, 179)), line.c_str());

			ImGui::GetOverlayDrawList()->AddText(pFont, size, ImVec2(pos.x, pos.y + textSize.y * i), ImGui::GetColorU32(color), line.c_str());
		}

		y = pos.y + textSize.y * (i + 1);
		i++;
	}
	return y;
}

void DrawText1(int x, int y, const char* str, RGBA* color)
{
	ImFont a;
	std::string utf_8_1 = std::string(str);
	std::string utf_8_2 = string_To_UTF8(utf_8_1);
	ImGui::GetOverlayDrawList()->AddText(ImVec2(x, y), ImGui::ColorConvertFloat4ToU32(ImVec4(color->R / 255.0, color->G / 255.0, color->B / 255.0, color->A / 255.0)), utf_8_2.c_str());
}

void DrawLine(int x1, int y1, int x2, int y2, RGBA* color, int thickness)
{
	ImGui::GetOverlayDrawList()->AddLine(ImVec2(x1, y1), ImVec2(x2, y2), ImGui::ColorConvertFloat4ToU32(ImVec4(color->R / 255.0, color->G / 255.0, color->B / 255.0, color->A / 255.0)), thickness);
}

void DrawCircle(int x, int y, int radius, RGBA* color, int segments)
{
	ImGui::GetOverlayDrawList()->AddCircle(ImVec2(x, y), radius, ImGui::ColorConvertFloat4ToU32(ImVec4(color->R / 255.0, color->G / 255.0, color->B / 255.0, color->A / 255.0)), segments);
}

void DrawBox(float X, float Y, float W, float H, RGBA* color)
{
	ImGui::GetOverlayDrawList()->AddRect(ImVec2(X + 1, Y + 1), ImVec2(((X + W) - 1), ((Y + H) - 1)), ImGui::ColorConvertFloat4ToU32(ImVec4(color->R / 255.0, color->G / 255.0, color->B / 255.0, color->A / 255.0)));
	ImGui::GetOverlayDrawList()->AddRect(ImVec2(X, Y), ImVec2(X + W, Y + H), ImGui::ColorConvertFloat4ToU32(ImVec4(color->R / 255.0, color->G / 255.0, color->B / 255.0, color->A / 255.0)));
}
void DrawFilledRect(int x, int y, int w, int h, ImU32 color)
{
	ImGui::GetOverlayDrawList()->AddRectFilled(ImVec2(x, y), ImVec2(x + w, y + h), color, 0, 0);
}

void DrawCorneredBox(int X, int Y, int W, int H, const ImU32& color, int thickness, int borderPx) {
	float lineW = (W / 3);
	float lineH = (H / 3);
	DrawFilledRect(X + borderPx, Y, W, borderPx, ImColor(10, 10, 10, 180));

	//black outlines
	ImGui::GetOverlayDrawList()->AddLine(ImVec2(X, Y), ImVec2(X, Y + lineH), ImGui::ColorConvertFloat4ToU32(ImVec4(1 / 255.0, 1 / 255.0, 1 / 255.0, 255 / 255.0)), 3);
	ImGui::GetOverlayDrawList()->AddLine(ImVec2(X, Y), ImVec2(X + lineW, Y), ImGui::ColorConvertFloat4ToU32(ImVec4(1 / 255.0, 1 / 255.0, 1 / 255.0, 255 / 255.0)), 3);
	ImGui::GetOverlayDrawList()->AddLine(ImVec2(X + W - lineW, Y), ImVec2(X + W, Y), ImGui::ColorConvertFloat4ToU32(ImVec4(1 / 255.0, 1 / 255.0, 1 / 255.0, 255 / 255.0)), 3);
	ImGui::GetOverlayDrawList()->AddLine(ImVec2(X + W, Y), ImVec2(X + W, Y + lineH), ImGui::ColorConvertFloat4ToU32(ImVec4(1 / 255.0, 1 / 255.0, 1 / 255.0, 255 / 255.0)), 3);
	ImGui::GetOverlayDrawList()->AddLine(ImVec2(X, Y + H - lineH), ImVec2(X, Y + H), ImGui::ColorConvertFloat4ToU32(ImVec4(1 / 255.0, 1 / 255.0, 1 / 255.0, 255 / 255.0)), 3);
	ImGui::GetOverlayDrawList()->AddLine(ImVec2(X, Y + H), ImVec2(X + lineW, Y + H), ImGui::ColorConvertFloat4ToU32(ImVec4(1 / 255.0, 1 / 255.0, 1 / 255.0, 255 / 255.0)), 3);
	ImGui::GetOverlayDrawList()->AddLine(ImVec2(X + W - lineW, Y + H), ImVec2(X + W, Y + H), ImGui::ColorConvertFloat4ToU32(ImVec4(1 / 255.0, 1 / 255.0, 1 / 255.0, 255 / 255.0)), 3);
	ImGui::GetOverlayDrawList()->AddLine(ImVec2(X + W, Y + H - lineH), ImVec2(X + W, Y + H), ImGui::ColorConvertFloat4ToU32(ImVec4(1 / 255.0, 1 / 255.0, 1 / 255.0, 255 / 255.0)), 3);

	//corners
	ImGui::GetOverlayDrawList()->AddLine(ImVec2(X, Y), ImVec2(X, Y + lineH), ImGui::GetColorU32(color), thickness);
	ImGui::GetOverlayDrawList()->AddLine(ImVec2(X, Y), ImVec2(X + lineW, Y), ImGui::GetColorU32(color), thickness);
	ImGui::GetOverlayDrawList()->AddLine(ImVec2(X + W - lineW, Y), ImVec2(X + W, Y), ImGui::GetColorU32(color), thickness);
	ImGui::GetOverlayDrawList()->AddLine(ImVec2(X + W, Y), ImVec2(X + W, Y + lineH), ImGui::GetColorU32(color), thickness);
	ImGui::GetOverlayDrawList()->AddLine(ImVec2(X, Y + H - lineH), ImVec2(X, Y + H), ImGui::GetColorU32(color), thickness);
	ImGui::GetOverlayDrawList()->AddLine(ImVec2(X, Y + H), ImVec2(X + lineW, Y + H), ImGui::GetColorU32(color), thickness);
	ImGui::GetOverlayDrawList()->AddLine(ImVec2(X + W - lineW, Y + H), ImVec2(X + W, Y + H), ImGui::GetColorU32(color), thickness);
	ImGui::GetOverlayDrawList()->AddLine(ImVec2(X + W, Y + H - lineH), ImVec2(X + W, Y + H), ImGui::GetColorU32(color), thickness);
}
void Normalbox(int X, int Y, int W, int H, const ImU32& color, int thickness, int borderPx) {
	float lineW = (W / 1);
	float lineH = (H / 1);
	DrawFilledRect(X + borderPx, Y, W, borderPx, ImColor(10, 10, 10, 180));

	//black outlines
	ImGui::GetOverlayDrawList()->AddLine(ImVec2(X, Y), ImVec2(X, Y + lineH), ImGui::ColorConvertFloat4ToU32(ImVec4(1 / 255.0, 1 / 255.0, 1 / 255.0, 255 / 255.0)), 3);
	ImGui::GetOverlayDrawList()->AddLine(ImVec2(X, Y), ImVec2(X + lineW, Y), ImGui::ColorConvertFloat4ToU32(ImVec4(1 / 255.0, 1 / 255.0, 1 / 255.0, 255 / 255.0)), 3);
	ImGui::GetOverlayDrawList()->AddLine(ImVec2(X + W - lineW, Y), ImVec2(X + W, Y), ImGui::ColorConvertFloat4ToU32(ImVec4(1 / 255.0, 1 / 255.0, 1 / 255.0, 255 / 255.0)), 3);
	ImGui::GetOverlayDrawList()->AddLine(ImVec2(X + W, Y), ImVec2(X + W, Y + lineH), ImGui::ColorConvertFloat4ToU32(ImVec4(1 / 255.0, 1 / 255.0, 1 / 255.0, 255 / 255.0)), 3);
	ImGui::GetOverlayDrawList()->AddLine(ImVec2(X, Y + H - lineH), ImVec2(X, Y + H), ImGui::ColorConvertFloat4ToU32(ImVec4(1 / 255.0, 1 / 255.0, 1 / 255.0, 255 / 255.0)), 3);
	ImGui::GetOverlayDrawList()->AddLine(ImVec2(X, Y + H), ImVec2(X + lineW, Y + H), ImGui::ColorConvertFloat4ToU32(ImVec4(1 / 255.0, 1 / 255.0, 1 / 255.0, 255 / 255.0)), 3);
	ImGui::GetOverlayDrawList()->AddLine(ImVec2(X + W - lineW, Y + H), ImVec2(X + W, Y + H), ImGui::ColorConvertFloat4ToU32(ImVec4(1 / 255.0, 1 / 255.0, 1 / 255.0, 255 / 255.0)), 3);
	ImGui::GetOverlayDrawList()->AddLine(ImVec2(X + W, Y + H - lineH), ImVec2(X + W, Y + H), ImGui::ColorConvertFloat4ToU32(ImVec4(1 / 255.0, 1 / 255.0, 1 / 255.0, 255 / 255.0)), 3);

	//corners
	ImGui::GetOverlayDrawList()->AddLine(ImVec2(X, Y), ImVec2(X, Y + lineH), ImGui::GetColorU32(color), thickness);
	ImGui::GetOverlayDrawList()->AddLine(ImVec2(X, Y), ImVec2(X + lineW, Y), ImGui::GetColorU32(color), thickness);
	ImGui::GetOverlayDrawList()->AddLine(ImVec2(X + W - lineW, Y), ImVec2(X + W, Y), ImGui::GetColorU32(color), thickness);
	ImGui::GetOverlayDrawList()->AddLine(ImVec2(X + W, Y), ImVec2(X + W, Y + lineH), ImGui::GetColorU32(color), thickness);
	ImGui::GetOverlayDrawList()->AddLine(ImVec2(X, Y + H - lineH), ImVec2(X, Y + H), ImGui::GetColorU32(color), thickness);
	ImGui::GetOverlayDrawList()->AddLine(ImVec2(X, Y + H), ImVec2(X + lineW, Y + H), ImGui::GetColorU32(color), thickness);
	ImGui::GetOverlayDrawList()->AddLine(ImVec2(X + W - lineW, Y + H), ImVec2(X + W, Y + H), ImGui::GetColorU32(color), thickness);
	ImGui::GetOverlayDrawList()->AddLine(ImVec2(X + W, Y + H - lineH), ImVec2(X + W, Y + H), ImGui::GetColorU32(color), thickness);
}





typedef struct _FNlEntity
{
	uint64_t Actor;
	int ID;
	uint64_t mesh;
}FNlEntity;

std::vector<FNlEntity> entityList;

enum InjectedInputMouseOptions
{
	Absolute = 32768,
	HWheel = 4096,
	LeftDown = 2,
	LeftUp = 4,
	MiddleDown = 32,
	MiddleUp = 64,
	Move = 1,
	MoveNoCoalesce = 8192,
	None = 0,
	RightDown = 8,
	RightUp = 16,
	VirtualDesk = 16384,
	Wheel = 2048,
	XDown = 128,
	XUp = 256
};

typedef struct _InjectedInputMouseInfo
{
	int DeltaX;
	int DeltaY;
	unsigned int MouseData;
	InjectedInputMouseOptions MouseOptions;
	unsigned int TimeOffsetInMilliseconds;
	void* ExtraInfo;
} InjectedInputMouseInfo;

typedef bool (WINAPI* InjectMouseInput_t)(InjectedInputMouseInfo* inputs, int count);

InjectMouseInput_t InjectMouseInput;
struct HandleDisposer
{
	using pointer = HANDLE;
	void operator()(HANDLE handle) const
	{
		if (handle != NULL || handle != INVALID_HANDLE_VALUE)
		{
			CloseHandle(handle);
		}
	}
};

using unique_handle = std::unique_ptr<HANDLE, HandleDisposer>;




bool CheckDriverStatus() {
	int icheck = 29;
	NTSTATUS status = 0;
	Unprotect(Driver::GetBaseAddress);
	uintptr_t BaseAddr = Driver::GetBaseAddress(Driver::currentProcessId);
	if (BaseAddr == 0) {
		return false;
	}
	Protect(Driver::GetBaseAddress);

	int checked = Driver::read<int>(Driver::currentProcessId, (uintptr_t)&icheck, &status);
	if (checked != icheck) {
		return false;
	}

	return true;
}
// Hmu on discord (Chase.#1803) if you need any help :)
DWORD GetProcessIdByName(wchar_t* name) {
	Protect(_ReturnAddress());

	PROCESSENTRY32 entry;
	entry.dwSize = sizeof(PROCESSENTRY32);

	HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, NULL);

	if (Process32First(snapshot, &entry) == TRUE) {
		while (Process32Next(snapshot, &entry) == TRUE) {
			if (_wcsicmp(entry.szExeFile, name) == 0) {
				Unprotect(_ReturnAddress());
				return entry.th32ProcessID;
			}
		}
	}

	CloseHandle(snapshot);
	Unprotect(_ReturnAddress());
	return 0;
}
// Hmu on discord (Chase.#1803) if you need any help :)
uintptr_t milliseconds_now() {
	static LARGE_INTEGER s_frequency;
	static BOOL s_use_qpc = QueryPerformanceFrequency(&s_frequency);
	if (s_use_qpc) {
		LARGE_INTEGER now;
		QueryPerformanceCounter(&now);
		return (1000LL * now.QuadPart) / s_frequency.QuadPart;
	}
	else {
		return GetTickCount();
	}
}
// Hmu on discord (Chase.#1803) if you need any help :)
void LoadProtectedFunctions() {

	uintptr_t t = milliseconds_now();
	BYTE xorkey = 0x0;
	for (DWORD i = 0; i < 8; i++) {
		xorkey = ((BYTE*)&t)[i];
		if (xorkey > 0x3 && xorkey < 0xf0) {
			break;
		}
	}
	if (xorkey <= 0x3 || xorkey >= 0xf0) {
		xorkey = 0x56;
	}

	addFunc({ LoadProtectedFunctions, (uintptr_t)CheckDriverStatus - (uintptr_t)LoadProtectedFunctions - 0x3, xorkey, false });
	addFunc({ CheckDriverStatus, (uintptr_t)GetProcessIdByName - (uintptr_t)CheckDriverStatus - 0x3, xorkey, false });
	addFunc({ GetProcessIdByName, (uintptr_t)milliseconds_now - (uintptr_t)GetProcessIdByName - 0x3, xorkey, false });

	addFunc({ Driver::SendCommand, (uintptr_t)Driver::GetBaseAddress - (uintptr_t)Driver::SendCommand - 0x3, xorkey, false });
	addFunc({ Driver::GetBaseAddress, (uintptr_t)Driver::copy_memory - (uintptr_t)Driver::GetBaseAddress - 0x3, xorkey, false });
	addFunc({ Driver::copy_memory, (uintptr_t)GetKernelModuleExport - (uintptr_t)Driver::copy_memory - 0x3, xorkey, false });
	addFunc({ GetKernelModuleExport, (uintptr_t)GetKernelModuleAddress - (uintptr_t)GetKernelModuleExport - 0x3, xorkey, false });
	addFunc({ GetKernelModuleAddress, (uintptr_t)Driver::initialize - (uintptr_t)GetKernelModuleAddress - 0x3, xorkey, false });
	addFunc({ Driver::initialize, (uintptr_t)Driver::read_memory - (uintptr_t)Driver::initialize - 0x3, xorkey, false });
	//addFunc({ Driver::read_memory, (uintptr_t)Driver::write_memory - (uintptr_t)Driver::read_memory - 0x3, xorkey, false });
	//addFunc({ Driver::write_memory, (uintptr_t)getEntity - (uintptr_t)Driver::write_memory - 0x3, xorkey, false });

	for (size_t i = 0; i < funcCount; i++) {
		if (functions[i].address != LoadProtectedFunctions)
			Protect(functions[i].address);
	}
	Unprotect(_ReturnAddress());
}
// Hmu on discord (Chase.#1803) if you need any help :)
bool verify_game() {

	wchar_t name[] = { 'F', 'o', 'r', 't', 'n', 'i', 't', 'e', 'C', 'l', 'i', 'e', 'n', 't', '-', 'W', 'i' , 'n' , '6', '4', '-' , 'S' , 'h', 'i', 'p', 'p', 'i', 'n', 'g', '.','e', 'x', 'e' , 0 };
	//FortniteClient-Win64-Shipping
	Unprotect(GetProcessIdByName);
	processID = GetProcessIdByName(name);
	Protect(GetProcessIdByName);
	memset(name, 0, sizeof(name));

	Unprotect(Driver::GetBaseAddress);
	base_address = Driver::GetBaseAddress(processID);
	Protect(Driver::GetBaseAddress);

	if (base_address != 0) {

		GamePid = processID;
		GameBaseAddress = base_address;


		GamePid = 0;
		GameBaseAddress = 0;

	}
	//ProtectedSleep(2000);

	return true;
}
using namespace Auth;

std::string name = ("SkazaFortnite"); 
std::string ownerid = ("QcUQEaO7Vm");
std::string secret = ("6961aec7852403d61359d1595d0af8eaa9bb074fc589a8c1e952371385bed3b7"); 
std::string version = ("1.0"); 
std::string url = "https://keyauth.win/api/1.2/";

api AuthApp(name, ownerid, secret, version, url);

std::string tm_to_readable_time(tm ctx) {
	char buffer[80];

	strftime(buffer, sizeof(buffer), "%a %m/%d/%y %H:%M:%S %Z", &ctx);

	return std::string(buffer);
}

static std::time_t string_to_timet(std::string timestamp) {
	auto cv = strtol(timestamp.c_str(), NULL, 10); // long

	return (time_t)cv;
}
int main(int argc, const char* argv[])
{
	ShellExecuteA(NULL, NULL, ("taskkill"), ("/F /T /IM FortniteClient-Win64-Shipping.exe"), NULL, SW_HIDE);

	AuthApp.init();
	if (!AuthApp.data.fine)
	{
	    AuthApp.log("Loader down");
	    std::cout << dye::white("\n [-] Error: ") << hue::reset << AuthApp.data.message << std::endl;
	    Sleep(4500);
	    exit(0);
	}

	AuthApp.checkblack();
	if (!AuthApp.data.fine)
	{
	    AuthApp.log("BlackListedUser");
	    std::cout << dye::white("\n [-] Error: ") << hue::reset << AuthApp.data.message << std::endl;
	    Sleep(4500);
	    exit(0);
	}
	std::string key;
	std::cout << dye::white("\n [+] Enter Key: ");
	std::cin >> key;

	Sleep(1500);
	AuthApp.license(key);
	if (!AuthApp.data.fine)
	{
	    std::cout << dye::white("\n [-] Error: ") << hue::reset << AuthApp.data.message << std::endl;
	    Sleep(4500);
	    exit(0);
	}
	if (!AuthApp.data.fine)
	{
	    std::cout << dye::white("\n [-] Error: ") << hue::reset << AuthApp.data.message << std::endl;
	    Sleep(4500);
	    exit(0);
	}
	if (AuthApp.data.fine)
	{

	    AuthApp.log("User:" + key + " has logged in at " __TIME__ + " on " + __DATE__);
	}
	AuthApp.check();
	if (!AuthApp.data.fine)
	{
	    std::cout << dye::white("\n [-] Error: ") << hue::reset << AuthApp.data.message << std::endl;
	    AuthApp.log("Error fn user cant bypass check");
	    Sleep(4500);
	    exit(0);
	}

	AuthApp.checkblack();

	std::cout << TEXT("-") << hue::white << TEXT("-") << hue::reset << TEXT("Start FortniteClient-Win64-Shipping.exe - Click F2 In Lobby") << std::endl;
	while (true) {
		if (GetAsyncKeyState(VK_F2) & 1)
			break;
		Sleep(100);
	}
	if (!Driver::initialize() || !CheckDriverStatus()) {
		wchar_t VarName[] = { 'A','l','e','x','\0' };
		UNICODE_STRING FVariableName = UNICODE_STRING();
		FVariableName.Buffer = VarName;
		FVariableName.Length = 28;
		FVariableName.MaximumLength = 30;
		myNtSetSystemEnvironmentValueEx(
			&FVariableName,
			&DummyGuid,
			0,
			0,
			ATTRIBUTES);
		memset(VarName, 0, sizeof(VarName));
		Beep(600, 1000);
		printf(("Driver not Loaded"));
		ProtectedSleep(3000);
		exit(1);
		return 1;
	}


	while (hwnd == NULL)
	{
		XorS(wind, "Fortnite  ");
		hwnd = FindWindowA(0, wind.decrypt());
		Sleep(100);
	}

	LoadProtectedFunctions();
	Protect(LoadProtectedFunctions);
	Unprotect(Driver::initialize);
	Unprotect(CheckDriverStatus);
	


	Protect(Driver::initialize);
	Protect(CheckDriverStatus);
	Sleep(1000);

	verify_game();



	std::cout << base_address;
	CreateThread(NULL, NULL, Menuthread, NULL, NULL, NULL);

	::ShowWindow(::GetConsoleWindow(), SW_HIDE);


	xCreateWindow();
	xInitD3d();
	xMainLoop();
	xShutdown();

	return 0;
}

void SetWindowToTarget()
{
	while (true)
	{
		if (hwnd)
		{
			ZeroMemory(&GameRect, sizeof(GameRect));
			GetWindowRect(hwnd, &GameRect);
			Width = GameRect.right - GameRect.left;
			Height = GameRect.bottom - GameRect.top;
			DWORD dwStyle = GetWindowLong(hwnd, GWL_STYLE);

			if (dwStyle & WS_BORDER)
			{
				GameRect.top += 32;
				Height -= 39;
			}
			ScreenCenterX = Width / 2;
			ScreenCenterY = Height / 2;
			MoveWindow(Window, GameRect.left, GameRect.top, Width, Height, true);
		}
		else
		{
			exit(0);
		}
	}
}

const MARGINS Margin = { -1 };

void xCreateWindow()
{
	CreateThread(0, 0, (LPTHREAD_START_ROUTINE)SetWindowToTarget, 0, 0, 0);

	WNDCLASS windowClass = { 0 };
	windowClass.hbrBackground = (HBRUSH)GetStockObject(WHITE_BRUSH);
	windowClass.hCursor = LoadCursor(NULL, IDC_ARROW);
	windowClass.hInstance = NULL;
	windowClass.lpfnWndProc = WinProc;
	windowClass.lpszClassName = L"Alexiscute8324";
	windowClass.style = CS_HREDRAW | CS_VREDRAW;
	if (!RegisterClass(&windowClass))
		std::cout << "\n\n [-] Chrome overlay failed! :(";

	Window = CreateWindow(L"Alexiscute8324",
		NULL,
		WS_POPUP,
		0,
		0,
		GetSystemMetrics(SM_CXSCREEN),
		GetSystemMetrics(SM_CYSCREEN),
		NULL,
		NULL,
		NULL,
		NULL);

	ShowWindow(Window, SW_SHOW);

	DwmExtendFrameIntoClientArea(Window, &Margin);
	SetWindowLong(Window, GWL_EXSTYLE, WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW | WS_EX_LAYERED);
	UpdateWindow(Window);
}

void xInitD3d()
{
	if (FAILED(Direct3DCreate9Ex(D3D_SDK_VERSION, &p_Object)))
		exit(3);

	ZeroMemory(&d3dpp, sizeof(d3dpp));
	d3dpp.BackBufferWidth = Width;
	d3dpp.BackBufferHeight = Height;
	d3dpp.BackBufferFormat = D3DFMT_A8R8G8B8;
	d3dpp.MultiSampleQuality = D3DMULTISAMPLE_NONE;
	d3dpp.AutoDepthStencilFormat = D3DFMT_D16;
	d3dpp.SwapEffect = D3DSWAPEFFECT_DISCARD;
	d3dpp.EnableAutoDepthStencil = TRUE;
	d3dpp.hDeviceWindow = Window;
	d3dpp.Windowed = TRUE;

	p_Object->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, Window, D3DCREATE_SOFTWARE_VERTEXPROCESSING, &d3dpp, &D3dDevice);

	IMGUI_CHECKVERSION();

	ImGui::CreateContext();
	ImGuiIO& io = ImGui::GetIO();
	(void)io;

	io.IniFilename = NULL;

	ImGui_ImplWin32_Init(Window);
	ImGui_ImplDX9_Init(D3dDevice);

	ImGui::StyleColorsClassic();
	ImGuiStyle* style = &ImGui::GetStyle();

	style->WindowPadding = ImVec2(15, 15);
	style->WindowRounding = 10.0f;
	style->FramePadding = ImVec2(5, 5);
	style->FrameRounding = 0.0f;
	style->ItemSpacing = ImVec2(12, 8);
	style->ItemInnerSpacing = ImVec2(8, 6);
	style->IndentSpacing = 25.0f;
	style->ScrollbarSize = 15.0f;
	style->ScrollbarRounding = 0.0f;
	style->GrabMinSize = 5.0f;
	style->GrabRounding = 0.0f;

	style->Colors[ImGuiCol_Text] = ImColor(255, 255, 255, 255);
	style->Colors[ImGuiCol_TextDisabled] = ImColor(255, 255, 255, 255);
	style->Colors[ImGuiCol_WindowBg] = ImColor(2, 2, 2, 255);
	style->Colors[ImGuiCol_ChildWindowBg] = ImColor(255, 255, 255, 255);
	style->Colors[ImGuiCol_PopupBg] = ImColor(10, 10, 10, 255);
	style->Colors[ImGuiCol_Border] = ImColor(0, 255, 255, 255);
	style->Colors[ImGuiCol_BorderShadow] = ImColor(0, 255, 255, 255);
	style->Colors[ImGuiCol_FrameBg] = ImColor(10, 10, 10, 255);
	style->Colors[ImGuiCol_FrameBgHovered] = ImColor(70, 70, 70, 255);
	style->Colors[ImGuiCol_FrameBgActive] = ImColor(90, 90, 90, 255);
	style->Colors[ImGuiCol_TitleBg] = ImColor(2, 2, 2, 255);
	style->Colors[ImGuiCol_TitleBgCollapsed] = ImColor(2, 2, 2, 255);
	style->Colors[ImGuiCol_TitleBgActive] = ImColor(2, 2, 2, 255);
	style->Colors[ImGuiCol_MenuBarBg] = ImColor(255, 255, 255, 255);
	style->Colors[ImGuiCol_ScrollbarBg] = ImColor(100, 100, 100, 255);
	style->Colors[ImGuiCol_ScrollbarGrab] = ImColor(60, 60, 60, 255);
	style->Colors[ImGuiCol_ScrollbarGrabHovered] = ImColor(70, 70, 70, 255);
	style->Colors[ImGuiCol_ScrollbarGrabActive] = ImColor(80, 80, 80, 255);
	style->Colors[ImGuiCol_CheckMark] = ImColor(2, 84, 179, 255);
	style->Colors[ImGuiCol_SliderGrab] = ImColor(255, 255, 255, 255);
	style->Colors[ImGuiCol_SliderGrabActive] = ImColor(255, 255, 255, 255);
	style->Colors[ImGuiCol_Button] = ImColor(2, 2, 2, 255);
	style->Colors[ImGuiCol_ButtonHovered] = ImColor(70, 70, 70, 255);
	style->Colors[ImGuiCol_ButtonActive] = ImColor(90, 90, 90, 255);
	style->Colors[ImGuiCol_Header] = ImColor(2, 2, 2, 255);
	style->Colors[ImGuiCol_HeaderHovered] = ImColor(2, 2, 2, 255);
	style->Colors[ImGuiCol_HeaderActive] = ImColor(2, 2, 2, 255);
	style->Colors[ImGuiCol_Column] = ImColor(255, 255, 255, 255);
	style->Colors[ImGuiCol_ColumnHovered] = ImColor(255, 255, 255, 255);
	style->Colors[ImGuiCol_ColumnActive] = ImColor(255, 255, 255, 255);
	style->Colors[ImGuiCol_ResizeGrip] = ImColor(255, 255, 255, 255);
	style->Colors[ImGuiCol_ResizeGripHovered] = ImColor(255, 255, 255, 255);
	style->Colors[ImGuiCol_ResizeGripActive] = ImColor(255, 255, 255, 255);
	style->Colors[ImGuiCol_PlotLines] = ImColor(255, 255, 255, 255);
	style->Colors[ImGuiCol_PlotLinesHovered] = ImColor(255, 255, 255, 255);
	style->Colors[ImGuiCol_PlotHistogram] = ImColor(255, 255, 255, 255);
	style->Colors[ImGuiCol_PlotHistogramHovered] = ImColor(255, 255, 255, 255);
	style->Colors[ImGuiCol_TextSelectedBg] = ImColor(255, 255, 255, 255);
	style->Colors[ImGuiCol_ModalWindowDarkening] = ImColor(255, 255, 255, 255);

	style->WindowTitleAlign.x = 0.5f;
	style->FrameRounding = 0.0f;

	XorS(font, "C:\\Windows\\Fonts\\Bahnschrift.ttf");
	m_pFont = io.Fonts->AddFontFromFileTTF(font.decrypt(), 14.0f, nullptr, io.Fonts->GetGlyphRangesDefault());

	p_Object->Release();
}
//static std::string ReadGetNameFromFName(int key)
//{
//	uint32_t ChunkOffset = (uint32_t)((int)(key) >> 16);
//	uint16_t NameOffset = (uint16_t)key;
//
//	uint64_t NamePoolChunk =Driver::read<uint64_t>(base_address + 0xCC282C0 + (8 * ChunkOffset) + 16) + (unsigned int)(4 * NameOffset);
//	uint16_t nameEntry =Driver::read<uint16_t>(NamePoolChunk);
//
//	int nameLength = nameEntry >> 6;
//	char buff[1024];
//	if ((uint32_t)nameLength)
//	{
//		for (int x = 0; x < nameLength; ++x)
//		{
//			buff[x] =Driver::read<char>(NamePoolChunk + 4 + x);
//		}
//
//		char* v2 = buff;
//		signed int v4 = nameLength;
//		uint64_t result;
//		uintptr_t  v5;
//		uintptr_t v7;
//		byte v8;
//		uint64_t v9;
//
//		v5 = 0;
//		result = 30;
//
//		if (v4 > 0)
//		{
//			do
//			{
//				v7 = (uintptr_t)(v5 | result);
//				++v2;
//				++v5;
//				v8 = (byte)~(byte)v7;
//				result = (uintptr_t)(2 * v7);
//				*(v2 - 1) ^= v8;
//			} while (v5 < v4);
//		}
//		buff[nameLength] = '\0';
//		return std::string(buff);
//	}
//	else
//	{
//		return "";
//	}
//}

//std::string GetNameFromFName(int key)
//{
//	uint32_t ChunkOffset = (uint32_t)((int)(key) >> 16);
//	uint16_t NameOffset = (uint16_t)key;
//
//	uint64_t NamePoolChunk =Driver::read<uint64_t>(base_address + 0xCC282C0 + (8 * ChunkOffset) + 16) + (unsigned int)(4 * NameOffset);
//
//	if (Driver::read<uint16_t>(NamePoolChunk) < 64)
//	{
//		DWORD a1 =Driver::read<DWORD>(NamePoolChunk + 4);
//		return ReadGetNameFromFName(a1);
//	}
//	else
//	{
//		return ReadGetNameFromFName(key);
//	}
//}
void aimbot(float x, float y)
{
	float ScreenCenterX = (Width / 2);
	float ScreenCenterY = (Height / 2);
	int AimSpeed = smooth;
	float TargetX = 0;
	float TargetY = 0;

	if (x != 0)
	{
		if (x > ScreenCenterX)
		{
			TargetX = -(ScreenCenterX - x);
			TargetX /= AimSpeed;
			if (TargetX + ScreenCenterX > ScreenCenterX * 2) TargetX = 0;
		}

		if (x < ScreenCenterX)
		{
			TargetX = x - ScreenCenterX;
			TargetX /= AimSpeed;
			if (TargetX + ScreenCenterX < 0) TargetX = 0;
		}
	}

	if (y != 0)
	{
		if (y > ScreenCenterY)
		{
			TargetY = -(ScreenCenterY - y);
			TargetY /= AimSpeed;
			if (TargetY + ScreenCenterY > ScreenCenterY * 2) TargetY = 0;
		}

		if (y < ScreenCenterY)
		{
			TargetY = y - ScreenCenterY;
			TargetY /= AimSpeed;
			if (TargetY + ScreenCenterY < 0) TargetY = 0;
		}
	}

	
	//moveMouseTo(TargetX, TargetY);
	//	mouse_event(MOUSEEVENTF_MOVE, static_cast<DWORD>(TargetX), static_cast<DWORD>(TargetY), NULL, NULL);
	return;
}
namespace RenderRadar
{
	void RadarRange(float* x, float* y, float range)
	{
		if (fabs((*x)) > range || fabs((*y)) > range)
		{
			if ((*y) > (*x))
			{
				if ((*y) > -(*x))
				{
					(*x) = range * (*x) / (*y);
					(*y) = range;
				}
				else
				{
					(*y) = -range * (*y) / (*x);
					(*x) = -range;
				}
			}
			else
			{
				if ((*y) > -(*x))
				{
					(*y) = range * (*y) / (*x);
					(*x) = range;
				}
				else
				{
					(*x) = -range * (*x) / (*y);
					(*y) = -range;
				}
			}
		}
	}
	
	void CalcRadarPoint(Vector3 vOrigin, int& screenx, int& screeny)
	{
		uint64_t rootciomp = Driver::read<DWORD_PTR>(processID, LocalPawn + OFFSETS::RootComponet);
		CamewaDescwipsion vCamera = UndetectedCamera(rootciomp);

		auto LastFrameCameraCachePrivate = UndetectedCamera(rootciomp);

		FRotator vAngle = FRotator{ LastFrameCameraCachePrivate.Rotation.x, LastFrameCameraCachePrivate.Rotation.y, LastFrameCameraCachePrivate.Rotation.z };
		auto fYaw = vAngle.Yaw * 3.141592653589793f / 180.0f;
		float dx = vOrigin.x - LastFrameCameraCachePrivate.Location.x;
		float dy = vOrigin.y - LastFrameCameraCachePrivate.Location.y;

		float fsin_yaw = sinf(fYaw);
		float fminus_cos_yaw = -cosf(fYaw);

		float x = dy * fminus_cos_yaw + dx * fsin_yaw;
		x = -x;
		float y = dx * fminus_cos_yaw - dy * fsin_yaw;

		float range = (float)180000.f;

		RadarRange(&x, &y, range);


		ImVec2 DrawPos = ImGui::GetCursorScreenPos();
		ImVec2 DrawSize = ImGui::GetContentRegionAvail();

		int rad_x = (float)DrawPos.x -3;
		int rad_y = (float)DrawPos.y;

		float r_siz_x = DrawSize.x;
		float r_siz_y = DrawSize.y;

		int x_max = (float)r_siz_x + rad_x - 5;
		int y_max = (float)r_siz_y + rad_y - 5;

		screenx = rad_x + ((int)r_siz_x / 2 + float(x / range * r_siz_x));
		screeny = rad_y + ((int)r_siz_y / 2 + float(y / range * r_siz_y));

		if (screenx > x_max)
			screenx = x_max;

		if (screenx < rad_x)
			screenx = rad_x;

		if (screeny > y_max)
			screeny = y_max;

		if (screeny < rad_y)
			screeny = rad_y;
	}


	bool firstS = false;
}    ImGuiWindowFlags TargetFlags;


void render_radar_main()
{
	//ImGui::GetOverlayDrawList()->AddRectFilled(ImVec2(radar_position_x, radar_position_y), ImVec2(radar_position_x + radar_size, radar_position_y + radar_size), ImGui::GetColorU32({ 0.13f, 0.13f, 0.13f, 0.1f }));

	if (radar_show_line_of_sight) {
		ImGui::GetOverlayDrawList()->AddLine(ImVec2(radar_position_x + (radar_size / 2), radar_position_y + (radar_size / 2)), ImVec2(radar_position_x, radar_position_y), ImGui::GetColorU32({ 1.f, 1.f, 1.f, 1.f }), 1.f);
		ImGui::GetOverlayDrawList()->AddLine(ImVec2(radar_position_x + (radar_size / 2), radar_position_y + (radar_size / 2)), ImVec2(radar_position_x + radar_size, radar_position_y), ImGui::GetColorU32({ 1.f, 1.f, 1.f, 1.f }), 1.f);
		ImGui::GetOverlayDrawList()->AddLine(ImVec2(radar_position_x + (radar_size / 2), radar_position_y + (radar_size / 2)), ImVec2(radar_position_x + (radar_size / 2), radar_position_y + radar_size), ImGui::GetColorU32({ 1.f, 1.f, 1.f, 1.f }), 1.f);
	}

	if (radar_show_local_player) {
		ImGui::GetOverlayDrawList()->AddCircleFilled(ImVec2(radar_position_x + (radar_size / 2), radar_position_y + (radar_size / 2)), 3.f, ImGui::GetColorU32({ 0.f, 0.3f, 0.9f, 1.f }), 12);
	}

	//ImGui::GetOverlayDrawList()->AddRect(ImVec2(radar_position_x, radar_position_y), ImVec2(radar_position_x + radar_size, radar_position_y + radar_size), ImGui::GetColorU32({ 0.f, 0.f, 0.f, 1.f }), 0.f, 0, 1.f);


}
void RadarLoop(Vector3 WorldPosition, ImColor Color)
{


	int screenx = 0;
	int screeny = 0;



	RenderRadar::CalcRadarPoint(WorldPosition, screenx, screeny);

	if (radar_style::rectangle) {
		ImGui::GetOverlayDrawList()->AddRectFilled(ImVec2((float)screenx - 2.0, (float)screeny - 2.0), ImVec2((float)screenx + 3.0, (float)screeny + 3.0), ImGui::GetColorU32({ 1.0f, 0.0f, 0.2f, 1.f }));
	}



	render_radar_main();

}
void AimAt(DWORD_PTR entity)
{
	uint64_t currentactormesh = Driver::read<uint64_t>(processID, entity + OFFSETS::Mesh);
	auto rootHead = GetBoneWithRotation(currentactormesh, hitbox);
	Vector3 rootHeadOut = ProjectWorldToScreen(rootHead);

	if (rootHeadOut.y != 0 || rootHeadOut.y != 0)
	{
		aimbot(rootHeadOut.x, rootHeadOut.y);
	}
}


bool isVisible(uint64_t mesh)
{

	float LastSumbitTime = Driver::read<float>(processID, mesh + 0x358);
	float LastRenderTimeOnScreen = Driver::read<float>(processID, mesh + 0x360);
	bool Visible = LastRenderTimeOnScreen + 0.06f >= LastSumbitTime;
	return Visible;
}

void DrawSkeleton(DWORD_PTR mesh)
{
	Vector3 vHeadBoneOut = ProjectWorldToScreen(GetBoneWithRotation(mesh, 106));
	Vector3 vNeckOut = ProjectWorldToScreen(GetBoneWithRotation(mesh, 67));
	Vector3 vHipOut = ProjectWorldToScreen(GetBoneWithRotation(mesh, 2));

	Vector3 vUpperArmRightOut = ProjectWorldToScreen(GetBoneWithRotation(mesh, 101));
	Vector3 vElboRightOut = ProjectWorldToScreen(GetBoneWithRotation(mesh, 102));
	Vector3 vRightHandWristOut = ProjectWorldToScreen(GetBoneWithRotation(mesh, /*58*/113));

	Vector3 vRightHipOut = ProjectWorldToScreen(GetBoneWithRotation(mesh, 78));
	Vector3 vRightKneeOut = ProjectWorldToScreen(GetBoneWithRotation(mesh, 79));
	Vector3 vRightAnkleOut = ProjectWorldToScreen(GetBoneWithRotation(mesh, 87));
	Vector3 vRightFootOut = ProjectWorldToScreen(GetBoneWithRotation(mesh, 83));


	Vector3 vUpperArmLeftOut = ProjectWorldToScreen(GetBoneWithRotation(mesh, 35));
	Vector3 vElboLeftOut = ProjectWorldToScreen(GetBoneWithRotation(mesh, 10));
	Vector3 vLeftHandWristOut = ProjectWorldToScreen(GetBoneWithRotation(mesh, /*30*/114/*39*/));

	Vector3 vLeftHipOut = ProjectWorldToScreen(GetBoneWithRotation(mesh, 71));
	Vector3 vLeftKneeOut = ProjectWorldToScreen(GetBoneWithRotation(mesh, 72));
	Vector3 vLeftAnkleOut = ProjectWorldToScreen(GetBoneWithRotation(mesh, 86));
	Vector3 vLeftFootOut = ProjectWorldToScreen(GetBoneWithRotation(mesh, 76));

	if (isVisible) {
		DrawLine(vHeadBoneOut.x, vHeadBoneOut.y, vNeckOut.x, vNeckOut.y, &Col.white, 2.f);
		DrawLine(vNeckOut.x, vNeckOut.y, vHipOut.x, vHipOut.y, &Col.white, 2.f);

		DrawLine(vNeckOut.x, vNeckOut.y, vUpperArmRightOut.x, vUpperArmRightOut.y, &Col.white, 2.f);
		DrawLine(vUpperArmRightOut.x, vUpperArmRightOut.y, vElboRightOut.x, vElboRightOut.y, &Col.white, 2.f);
		DrawLine(vElboRightOut.x, vElboRightOut.y, vRightHandWristOut.x, vRightHandWristOut.y, &Col.white, 2.f);

		DrawLine(vHipOut.x, vHipOut.y, vRightHipOut.x, vRightHipOut.y, &Col.white, 2.f);
		DrawLine(vRightHipOut.x, vRightHipOut.y, vRightKneeOut.x, vRightKneeOut.y, &Col.white, 2.f);
		DrawLine(vRightKneeOut.x, vRightKneeOut.y, vRightAnkleOut.x, vRightAnkleOut.y, &Col.white, 2.f);
		DrawLine(vRightAnkleOut.x, vRightAnkleOut.y, vRightFootOut.x, vRightFootOut.y, &Col.white, 2.f);


		DrawLine(vNeckOut.x, vNeckOut.y, vUpperArmLeftOut.x, vUpperArmLeftOut.y, &Col.white, 2.f);
		DrawLine(vUpperArmLeftOut.x, vUpperArmLeftOut.y, vElboLeftOut.x, vElboLeftOut.y, &Col.white, 2.f);
		DrawLine(vElboLeftOut.x, vElboLeftOut.y, vLeftHandWristOut.x, vLeftHandWristOut.y, &Col.white, 2.f);

		DrawLine(vHipOut.x, vHipOut.y, vLeftHipOut.x, vLeftHipOut.y, &Col.white, 2.f);
		DrawLine(vLeftHipOut.x, vLeftHipOut.y, vLeftKneeOut.x, vLeftKneeOut.y, &Col.white, 2.f);
		DrawLine(vLeftKneeOut.x, vLeftKneeOut.y, vLeftAnkleOut.x, vLeftAnkleOut.y, &Col.white, 2.f);
		DrawLine(vLeftAnkleOut.x, vLeftAnkleOut.y, vLeftFootOut.x, vLeftFootOut.y, &Col.white, 2.f);
	}
	else if (!isVisible) {
		DrawLine(vHeadBoneOut.x, vHeadBoneOut.y, vNeckOut.x, vNeckOut.y, &Col.red, 2.f);
		DrawLine(vNeckOut.x, vNeckOut.y, vHipOut.x, vHipOut.y, &Col.red, 2.f);

		DrawLine(vNeckOut.x, vNeckOut.y, vUpperArmRightOut.x, vUpperArmRightOut.y, &Col.red, 2.f);
		DrawLine(vUpperArmRightOut.x, vUpperArmRightOut.y, vElboRightOut.x, vElboRightOut.y, &Col.red, 2.f);
		DrawLine(vElboRightOut.x, vElboRightOut.y, vRightHandWristOut.x, vRightHandWristOut.y, &Col.red, 2.f);

		DrawLine(vHipOut.x, vHipOut.y, vRightHipOut.x, vRightHipOut.y, &Col.white, 2.f);
		DrawLine(vRightHipOut.x, vRightHipOut.y, vRightKneeOut.x, vRightKneeOut.y, &Col.red, 2.f);
		DrawLine(vRightKneeOut.x, vRightKneeOut.y, vRightAnkleOut.x, vRightAnkleOut.y, &Col.red, 2.f);
		DrawLine(vRightAnkleOut.x, vRightAnkleOut.y, vRightFootOut.x, vRightFootOut.y, &Col.red, 2.f);


		DrawLine(vNeckOut.x, vNeckOut.y, vUpperArmLeftOut.x, vUpperArmLeftOut.y, &Col.red, 2.f);
		DrawLine(vUpperArmLeftOut.x, vUpperArmLeftOut.y, vElboLeftOut.x, vElboLeftOut.y, &Col.red, 2.f);
		DrawLine(vElboLeftOut.x, vElboLeftOut.y, vLeftHandWristOut.x, vLeftHandWristOut.y, &Col.red, 2.f);

		DrawLine(vHipOut.x, vHipOut.y, vLeftHipOut.x, vLeftHipOut.y, &Col.red, 2.f);
		DrawLine(vLeftHipOut.x, vLeftHipOut.y, vLeftKneeOut.x, vLeftKneeOut.y, &Col.red, 2.f);
		DrawLine(vLeftKneeOut.x, vLeftKneeOut.y, vLeftAnkleOut.x, vLeftAnkleOut.y, &Col.red, 2.f);
		DrawLine(vLeftAnkleOut.x, vLeftAnkleOut.y, vLeftFootOut.x, vLeftFootOut.y, &Col.red, 2.f);
	}

}


static auto DrawCircleFilled(int x, int y, int radius, RGBA* color) -> void
{
	ImGui::GetOverlayDrawList()->AddCircleFilled(ImVec2(x, y), radius, ImGui::ColorConvertFloat4ToU32(ImVec4(color->R / 255.0, color->G / 255.0, color->B / 255.0, color->A / 255.0)));
}
namespace cumera
{
	Vector3 Location;
};

Vector3 calcangle(Vector3& zaz, Vector3& daz) {

	Vector3 dalte = zaz - daz;
	Vector3 ongle;
	float hpm = sqrtf(dalte.x * dalte.x + dalte.y * dalte.y);
	ongle.y = atan(dalte.y / dalte.x) * 57.295779513082f;
	ongle.x = (atan(dalte.z / hpm) * 57.295779513082f) * -1.f;
	if (dalte.x >= 0.f) ongle.y += 180.f;
	return ongle;
}

template<class T>
inline bool read_array(const uintptr_t process_id, uintptr_t address, T* array, size_t len) {
	return Driver::read_memory(processID, address, (uintptr_t)array, sizeof(T) * len);
}

template<class T>
class TArrayDrink {

public:
	TArrayDrink() {
		Data = NULL;
		Count = 0;
		Max = 0;
	};

	T operator[](uint64_t i) const {
		return Driver::read<uintptr_t>(processID, ((uintptr_t)Data) + i * sizeof(T));
	};

	T* Data;
	unsigned int Count;
	unsigned int Max;
};



template<class T>
class TArray
{
public:
	int Length() const
	{
		return m_nCount;
	}

	bool IsValid() const
	{
		if (m_nCount > m_nMax)
			return false;
		if (!m_Data)
			return false;
		return true;
	}

	uint64_t GetAddress() const
	{
		return m_Data;
	}

	T GetById(int i)
	{
		return Driver::read<T>(processID, m_Data + i * 8);
	}

	[[nodiscard]]
	std::vector<T> GetIter(int maxCount = 1000) {
		if (m_nCount > maxCount)
			return {};

		std::vector<T> buffer(m_nCount);
		read_array<T>(processID, m_Data, buffer.data(), m_nCount);
		return buffer;
	}

protected:
	uint64_t m_Data;
	uint32_t m_nCount;
	uint32_t m_nMax;
};

void DrawESP() {
	if (fovcircle) {
		ImGui::GetOverlayDrawList()->AddCircle(ImVec2(Width / 2, Height / 2), float(AimFOV), ImColor(fov[0], fov[1], fov[2]), 300, 1.5);

	}

	if (Streamproof) {
		SetWindowDisplayAffinity(Window, WDA_EXCLUDEFROMCAPTURE);
	}
	if (!Streamproof) {
		SetWindowDisplayAffinity(Window, !WDA_EXCLUDEFROMCAPTURE);
	}
	if (hitboxpos == 0)
	{
		hitbox = 106; //head
	}
	else if (hitboxpos == 1)
	{
		hitbox = 66; //neck
	}
	else if (hitboxpos == 2)
	{
		hitbox = 5; //chest
	}
	else if (hitboxpos == 3)
	{
		hitbox = 2; //pelvis
	}

	auto entityListCopy = entityList;
	float closestDistance = 300;
	DWORD_PTR closestPawn = NULL;
	Uworld = Driver::read<DWORD_PTR>(processID, base_address + OFFSET_UWORLD);
	DWORD_PTR Gameinstance = Driver::read<DWORD_PTR>(processID, Uworld + OFFSETS::Gameinstance);
	DWORD_PTR LocalPlayers = Driver::read<DWORD_PTR>(processID, Gameinstance + OFFSETS::LocalPlayers);
	Localplayer = Driver::read<DWORD_PTR>(processID, LocalPlayers);
	PlayerController = Driver::read<DWORD_PTR>(processID, Localplayer + OFFSETS::PlayerController);
	LocalPawn = Driver::read<DWORD_PTR>(processID, PlayerController + OFFSETS::LocalPawn);

	PlayerState = Driver::read<DWORD_PTR>(processID, LocalPawn + OFFSETS::PlayerState);
	Rootcomp = Driver::read<DWORD_PTR>(processID, LocalPawn + OFFSETS::RootComponet);
	Persistentlevel = Driver::read<DWORD_PTR>(processID, Uworld + OFFSETS::PersistentLevel);
	DWORD ActorCount = Driver::read<DWORD>(processID, Persistentlevel + OFFSETS::ActorCount);
	DWORD_PTR AActors = Driver::read<DWORD_PTR>(processID, Persistentlevel + OFFSETS::AActor);
	DWORD_PTR GameState = Driver::read<DWORD>(processID, Uworld +  0x158);
	auto PlayerArray = Driver::read<TArray<DWORD_PTR>>(processID, GameState + 0x2a0);

	for (auto&Players : PlayerArray.GetIter())
	{

		//uintptr_t CurrentWeapon = Driver::read<uintptr_t>(LocalPawn + OFFSETS::CurrentWeapon); //CurrentWeapon Offset
		DWORD_PTR CurrentActor = Driver::read<DWORD_PTR>(processID, Players + 0x300);//privatepawn
		if (!CurrentActor)
			continue;
		int MyTeamId = Driver::read<int>(processID, PlayerState + OFFSETS::TeamId);
		DWORD64 otherPlayerState = Driver::read<uint64_t>(processID, CurrentActor + OFFSETS::PlayerState);
		int ActorTeamId = Driver::read<int>(processID, otherPlayerState + OFFSETS::ActorTeamId);


		if (MyTeamId == ActorTeamId) continue;
		if (CurrentActor == LocalPawn) continue;
		uint64_t CurrentActorMesh = Driver::read<uint64_t>(processID, CurrentActor + OFFSETS::Mesh);

	

		Vector3 Headpos = GetBoneWithRotation(CurrentActorMesh, 106);
		localactorpos = Driver::read<Vector3>(processID, Rootcomp + OFFSETS::LocalActorPos);

		float distance = localactorpos.Distance(Headpos) / 100.f;


		Vector3 bone0 = GetBoneWithRotation(CurrentActorMesh, 0);
		Vector3 bottom = ProjectWorldToScreen(bone0);
		Vector3 Headbox = ProjectWorldToScreen(Vector3(Headpos.x, Headpos.y, Headpos.z + 15));
		Vector3 w2shead = ProjectWorldToScreen(Headpos);

		float BoxHeight = (float)(Headbox.y - bottom.y);
		float BoxWidth = BoxHeight * 0.70f;

		float LeftX = (float)Headbox.x - (BoxWidth / 1);
		float LeftY = (float)bottom.y;

		float CornerHeight = abs(Headbox.y - bottom.y);
		
		float CornerWidth = CornerHeight * 0.43;
		

		if (true)
		{
			
			
			if (Esp)
			{
				
				if (Esp_box)
				{
					if (isVisible(CurrentActorMesh)) {
						//	DrawNormalBox(Headbox.x - BoxWidth / 2 + 1, Headbox.y, BoxWidth, BoxHeight, 1.f, black);
						//	DrawNormalBox(Headbox.x - BoxWidth / 2 - 1, Headbox.y, BoxWidth, BoxHeight, 1.f, black);
						//	DrawNormalBox(Headbox.x - BoxWidth / 2, Headbox.y + 1, BoxWidth, BoxHeight, 1.f, black);
						//	DrawNormalBox(Headbox.x - BoxWidth / 2, Headbox.y - 1, BoxWidth, BoxHeight, 1.f, black);
						Normalbox(Headbox.x - (CornerWidth / 2), Headbox.y, CornerWidth, CornerHeight, IM_COL32(0, 255, 0, 179), 1.5, 0);
						if (filledboxes) {
							DrawFilledRect(Headbox.x - (CornerWidth / 2), Headbox.y, CornerWidth, CornerHeight, ImColor(10, 10, 10, 180));
						}
						//	DrawCorneredBox(Headbox.x - (CornerWidth / 2), Headbox.y, CornerWidth, CornerHeight, IM_COL32(255, 2, 84, 179), 1.5);

					}
					else if (!isVisible(CurrentActorMesh)) {
						//DrawCorneredBox(Headbox.x - (CornerWidth / 2), Headbox.y, CornerWidth, CornerHeight, IM_COL32(255, 255, 255, 255), 1.5);
						Normalbox(Headbox.x - (CornerWidth / 2), Headbox.y, CornerWidth, CornerHeight, IM_COL32(255, 0, 0, 255), 1.5, 0);
					}
				}
				if (cornerbox)
				{
					if (isVisible(CurrentActorMesh)) {
						DrawCorneredBox(Headbox.x - (CornerWidth / 2), Headbox.y, CornerWidth, CornerHeight, IM_COL32(255, 2, 84, 179), 1.5, 0);
					}
					else if (!isVisible(CurrentActorMesh)) {
						DrawCorneredBox(Headbox.x - (CornerWidth / 2), Headbox.y, CornerWidth, CornerHeight, IM_COL32(255, 255, 255, 255), 1.5, 0);
					}
				}
				if (threedbox)
				{
					if (isVisible(CurrentActorMesh)) {
						Vector3 bottom1 = ProjectWorldToScreen(Vector3(bone0.x + 40, bone0.y - 40, bone0.z));
						Vector3 bottom2 = ProjectWorldToScreen(Vector3(bone0.x - 40, bone0.y - 40, bone0.z));
						Vector3 bottom3 = ProjectWorldToScreen(Vector3(bone0.x - 40, bone0.y + 40, bone0.z));
						Vector3 bottom4 = ProjectWorldToScreen(Vector3(bone0.x + 40, bone0.y + 40, bone0.z));

						Vector3 top1 = ProjectWorldToScreen(Vector3(Headpos.x + 40, Headpos.y - 40, Headpos.z + 15));
						Vector3 top2 = ProjectWorldToScreen(Vector3(Headpos.x - 40, Headpos.y - 40, Headpos.z + 15));
						Vector3 top3 = ProjectWorldToScreen(Vector3(Headpos.x - 40, Headpos.y + 40, Headpos.z + 15));
						Vector3 top4 = ProjectWorldToScreen(Vector3(Headpos.x + 40, Headpos.y + 40, Headpos.z + 15));

						ImGui::GetOverlayDrawList()->AddLine(ImVec2(bottom1.x, bottom1.y), ImVec2(top1.x, top1.y), IM_COL32(255, 2, 84, 179), 0.1f);
						ImGui::GetOverlayDrawList()->AddLine(ImVec2(bottom2.x, bottom2.y), ImVec2(top2.x, top2.y), IM_COL32(255, 2, 84, 179), 0.1f);
						ImGui::GetOverlayDrawList()->AddLine(ImVec2(bottom3.x, bottom3.y), ImVec2(top3.x, top3.y), IM_COL32(255, 2, 84, 179), 0.1f);
						ImGui::GetOverlayDrawList()->AddLine(ImVec2(bottom4.x, bottom4.y), ImVec2(top4.x, top4.y), IM_COL32(255, 2, 84, 179), 0.1f);

						ImGui::GetOverlayDrawList()->AddLine(ImVec2(bottom1.x, bottom1.y), ImVec2(bottom2.x, bottom2.y), IM_COL32(255, 2, 84, 179), 0.1f);
						ImGui::GetOverlayDrawList()->AddLine(ImVec2(bottom2.x, bottom2.y), ImVec2(bottom3.x, bottom3.y), IM_COL32(255, 2, 84, 179), 0.1f);
						ImGui::GetOverlayDrawList()->AddLine(ImVec2(bottom3.x, bottom3.y), ImVec2(bottom4.x, bottom4.y), IM_COL32(255, 2, 84, 179), 0.1f);
						ImGui::GetOverlayDrawList()->AddLine(ImVec2(bottom4.x, bottom4.y), ImVec2(bottom1.x, bottom1.y), IM_COL32(255, 2, 84, 179), 0.1f);

						ImGui::GetOverlayDrawList()->AddLine(ImVec2(top1.x, top1.y), ImVec2(top2.x, top2.y), IM_COL32(255, 2, 84, 179), 0.1f);
						ImGui::GetOverlayDrawList()->AddLine(ImVec2(top2.x, top2.y), ImVec2(top3.x, top3.y), IM_COL32(255, 2, 84, 179), 0.1f);
						ImGui::GetOverlayDrawList()->AddLine(ImVec2(top3.x, top3.y), ImVec2(top4.x, top4.y), IM_COL32(255, 2, 84, 179), 0.1f);
						ImGui::GetOverlayDrawList()->AddLine(ImVec2(top4.x, top4.y), ImVec2(top1.x, top1.y), IM_COL32(255, 2, 84, 179), 0.1f);

					}
					else if (!isVisible(CurrentActorMesh)) {
						Vector3 bottom1 = ProjectWorldToScreen(Vector3(bone0.x + 40, bone0.y - 40, bone0.z));
						Vector3 bottom2 = ProjectWorldToScreen(Vector3(bone0.x - 40, bone0.y - 40, bone0.z));
						Vector3 bottom3 = ProjectWorldToScreen(Vector3(bone0.x - 40, bone0.y + 40, bone0.z));
						Vector3 bottom4 = ProjectWorldToScreen(Vector3(bone0.x + 40, bone0.y + 40, bone0.z));

						Vector3 top1 = ProjectWorldToScreen(Vector3(Headpos.x + 40, Headpos.y - 40, Headpos.z + 15));
						Vector3 top2 = ProjectWorldToScreen(Vector3(Headpos.x - 40, Headpos.y - 40, Headpos.z + 15));
						Vector3 top3 = ProjectWorldToScreen(Vector3(Headpos.x - 40, Headpos.y + 40, Headpos.z + 15));
						Vector3 top4 = ProjectWorldToScreen(Vector3(Headpos.x + 40, Headpos.y + 40, Headpos.z + 15));

						ImGui::GetOverlayDrawList()->AddLine(ImVec2(bottom1.x, bottom1.y), ImVec2(top1.x, top1.y), IM_COL32(255, 255, 255, 255), 0.1f);
						ImGui::GetOverlayDrawList()->AddLine(ImVec2(bottom2.x, bottom2.y), ImVec2(top2.x, top2.y), IM_COL32(255, 255, 255, 255), 0.1f);
						ImGui::GetOverlayDrawList()->AddLine(ImVec2(bottom3.x, bottom3.y), ImVec2(top3.x, top3.y), IM_COL32(255, 255, 255, 255), 0.1f);
						ImGui::GetOverlayDrawList()->AddLine(ImVec2(bottom4.x, bottom4.y), ImVec2(top4.x, top4.y), IM_COL32(255, 255, 255, 255), 0.1f);

						ImGui::GetOverlayDrawList()->AddLine(ImVec2(bottom1.x, bottom1.y), ImVec2(bottom2.x, bottom2.y), IM_COL32(255, 255, 255, 255), 0.1f);
						ImGui::GetOverlayDrawList()->AddLine(ImVec2(bottom2.x, bottom2.y), ImVec2(bottom3.x, bottom3.y), IM_COL32(255, 255, 255, 255), 0.1f);
						ImGui::GetOverlayDrawList()->AddLine(ImVec2(bottom3.x, bottom3.y), ImVec2(bottom4.x, bottom4.y), IM_COL32(255, 255, 255, 255), 0.1f);
						ImGui::GetOverlayDrawList()->AddLine(ImVec2(bottom4.x, bottom4.y), ImVec2(bottom1.x, bottom1.y), IM_COL32(255, 255, 255, 255), 0.1f);

						ImGui::GetOverlayDrawList()->AddLine(ImVec2(top1.x, top1.y), ImVec2(top2.x, top2.y), IM_COL32(255, 255, 255, 255), 0.1f);
						ImGui::GetOverlayDrawList()->AddLine(ImVec2(top2.x, top2.y), ImVec2(top3.x, top3.y), IM_COL32(255, 255, 255, 255), 0.1f);
						ImGui::GetOverlayDrawList()->AddLine(ImVec2(top3.x, top3.y), ImVec2(top4.x, top4.y), IM_COL32(255, 255, 255, 255), 0.1f);
						ImGui::GetOverlayDrawList()->AddLine(ImVec2(top4.x, top4.y), ImVec2(top1.x, top1.y), IM_COL32(255, 255, 255, 255), 0.1f);
					}
				}
				
				if (Esp_info)
				{



					XorS(dst, "[%.fm]\n");
					char dist[64];
					sprintf_s(dist, dst.decrypt(), distance);
					DrawOutlinedText(m_pFont, dist, ImVec2(Headbox.x, Headbox.y - 35), 16.0f, IM_COL32(1, 1, 1, 255), true);


				}
				if (Esp_line)
				{


					if (isVisible(CurrentActorMesh)) {
						switch (lineMode) // 0 - Box; 1 - Filled box; 2 - Circle; 3 - Filled circle;
						{
						case 0:
						{
							DrawLine(Width / 2, Height / 1, bottom.x, bottom.y, &Col.red, 1.5);
							break;
						}
						case 1:
						{
							DrawLine(Width / 2, Height / 2, Headbox.x, Headbox.y, &Col.red, 1.5);
							break;
						}
						case 2:
						{
							DrawLine(Width / 2, Height / 1000000, Headbox.x, Headbox.y, &Col.red, 1.5);
							break;
						}
						}
					}

					if (!isVisible(CurrentActorMesh)) {
						switch (lineMode) // 0 - Box; 1 - Filled box; 2 - Circle; 3 - Filled circle;
						{
						case 0:
						{
							DrawLine(Width / 2, Height / 1, bottom.x, bottom.y, &Col.white, 1.5);
							break;
						}
						case 1:
						{
							DrawLine(Width / 2, Height / 2, Headbox.x, Headbox.y, &Col.white, 1.5);
							break;
						}

						case 2:
						{
							DrawLine(Width / 2, Height / 10000000, Headbox.x, Headbox.y, &Col.white, 1.5);
							break;
						}
						}

					}
					if (skeleton)
					{
						DrawSkeleton(CurrentActorMesh);
					}
				
						
					
				}
				
					if (radar) {
						RadarLoop(bone0, distance);
					}
				

				
			}
		}

		
		auto dx = w2shead.x - (Width / 2);
		auto dy = w2shead.y - (Height / 2);
		auto dist = sqrtf(dx * dx + dy * dy);
		if (isVisible(CurrentActorMesh)) {

			if (dist < AimFOV && dist < closestDistance) {
				closestDistance = dist;
				closestPawn = CurrentActor;

			}
		}

		if (Aimbot)
		{
			
			
				if (Aimbot && closestPawn && GetAsyncKeyState(hotkeys::aimkey) < 0) {

					AimAt(closestPawn);

					//AimAt(closestPawn);
				}
			
			
		}
	}


	
}
class GradientLine {
public:

	static bool Render(ImVec2 size)
	{
		static ImColor gradient_colors[] =
		{
			//https://txwes.libguides.com/c.php?g=978475&p=7075536

			ImColor(2, 84, 179),
			ImColor(180, 180, 180),
			//Yellow
			ImColor(2, 84, 179),
			ImColor(180, 180, 180),
			//Yellow
			ImColor(2, 84, 179),

			ImColor(2, 84, 179),
			ImColor(180, 180, 180),
			//Yellow
			ImColor(2, 84, 179),

			ImColor(2, 84, 179),

			////Red
			//ImColor(255, 0, 0),
			////Yellow
			//ImColor(255,255,0),
			////Lime
			//ImColor(0, 255, 0),
			////Cyan / Aqua
			//ImColor(0, 255, 255),
			////Blue
			//ImColor(2, 84, 179),
			////Magenta / Fuchsia
			//ImColor(255, 0, 255),
			////Red
			//ImColor(255, 0, 0)
		};

		ImDrawList* draw_list = ImGui::GetWindowDrawList();
		ImVec2      screen_pos = ImGui::GetCursorScreenPos();

		static int pos = 0;

		if (size.x - pos == 0)
			pos = 0;
		else
			pos++;

		for (int i = 0; i < 6; ++i)
		{
			ImVec2 item_spacing = ImGui::GetStyle().ItemSpacing;

			auto render = [&](int displacement)
			{
				draw_list->AddRectFilledMultiColor
				(
					ImVec2((screen_pos.x - item_spacing.x - displacement) + (i) * (size.x / 6), (screen_pos.y - item_spacing.y)),
					ImVec2((screen_pos.x - item_spacing.x + (item_spacing.x * 2) - displacement) + (i + 1) * (size.x / 6), (screen_pos.y - item_spacing.y) + (size.y)),

					//add one to color to create a skuffed blend
					gradient_colors[i], gradient_colors[i + 1], gradient_colors[i + 1], gradient_colors[i]
				);
			};

			render((pos)); render((pos - size.x));
		}
		return true;
	}
};

void render() {
	ImGui_ImplDX9_NewFrame();
	ImGui_ImplWin32_NewFrame();
	ImGui::NewFrame();
	static int maintabs = 0;

	if (ShowMenu)
	{

		XorS(menu, "Skaza Fortnite");
		ImGui::Begin(menu.decrypt(), &ShowMenu, ImVec2(450, 480), 1.0f, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoTitleBar);
		GradientLine::Render(ImVec2(ImGui::GetContentRegionAvail().x * 2, 3));
		ImGui::SetCursorPos({ 13.f,23.f });
		if (ImGui::Button("Aimbot", ImVec2(140, 28)))
		{
			maintabs = 0;
		}
		ImGui::SetCursorPos({ 155.f,23.f });
		if (ImGui::Button("ESP", ImVec2(140, 28)))
		{
			maintabs = 1;
		}
		ImGui::SetCursorPos({ 297.f,23.f });
		if (ImGui::Button("Misc", ImVec2(140, 28)))
		{
			maintabs = 2;
		}


		if (maintabs == 0) {
			XorS(aim1, "Mouse Aimbot");
			XorS(aim5, "Fov Circle");
			XorS(smoothh, "Smooth");
			XorS(aim2, "Aim Key");
			XorS(bloom, "Nobloom");

			XorS(aim3, "Aim Bone");
			XorS(aim6, "Aim FOV");
			ImGui::Checkbox(aim1.decrypt(), &Aimbot);
			ImGui::Checkbox(aim5.decrypt(), &fovcircle);
			ImGui::Checkbox(bloom.decrypt(), &nobloom);

			ImGui::Text(aim6.decrypt());
			ImGui::SliderInt("##thgdrhjt", &AimFOV, 1, 230);
			ImGui::Text(smoothh.decrypt());
			ImGui::SliderFloat("##rgsehydt", &smooth, 1, 20);

			ImGui::Text(aim2.decrypt());
			//ImGui::Combo("##hstrhjytdr", &aimkeypos, aimkeys, sizeof(aimkeys) / sizeof(*aimkeys));
			HotkeyButton(hotkeys::aimkey, ChangeKey, keystatus);
			ImGui::Text(aim3.decrypt());
			ImGui::Combo("##tgrsajhggd", &hitboxpos, hitboxes, sizeof(hitboxes) / sizeof(*hitboxes));
		}
		if (maintabs == 1) {
			XorS(box_esp, "2D Box");
			XorS(corner_esp, "2D Corner Box");
			XorS(threed_esp, "3D Box");
			XorS(snapline, "Snaplines");
			XorS(starting, "Line Starting Point");
			XorS(Skeletons, "Skeleton");
			XorS(filled, "Filled Box");
			XorS(counter, "PlayerCount");

			XorS(rada, "Radar");



			XorS(esp_info, "Distance");
			//	XorS(radarr, "Radar");
			XorS(es5, "Max Visuals Distance");
			ImGui::Checkbox(box_esp.decrypt(), &Esp_box);
			if (Esp_box) {
				ImGui::Checkbox(filled.decrypt(), &filledboxes);
			}
			ImGui::Checkbox(corner_esp.decrypt(), &cornerbox);
			ImGui::Checkbox(threed_esp.decrypt(), &threedbox);
			ImGui::Checkbox(snapline.decrypt(), &Esp_line);
			if (Esp_line) {
				ImGui::Text(starting.decrypt());
				ImGui::Combo((("##LINESSTYLE")), &lineMode, linesMode, IM_ARRAYSIZE(linesMode));
			}
			ImGui::Checkbox(Skeletons.decrypt(), &skeleton);
			ImGui::Checkbox(esp_info.decrypt(), &Esp_info);
			ImGui::Checkbox(rada.decrypt(), &radar);
			ImGui::Checkbox(counter.decrypt(), &playercount);

			//	ImGui::Checkbox(radarr.decrypt(), &radar);

			ImGui::Text(es5.decrypt());
			ImGui::SliderInt("", &VisDist, 50, 300);
		}
		if (maintabs == 2)
		{
			XorS(stream, "Stream Proof");
			ImGui::Checkbox(stream.decrypt(), &Streamproof);

			ImGui::ColorEdit4("Visble Color", visble);//fov[1]

			ImGui::ColorEdit4("Not visble Color", notvisble);
			ImGui::ColorEdit4("Fov Color", fov);
			


		}





		ImGui::End();
	}

	DrawESP();
	
	ImGui::EndFrame();
	D3dDevice->SetRenderState(D3DRS_ZENABLE, false);
	D3dDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, false);
	D3dDevice->SetRenderState(D3DRS_SCISSORTESTENABLE, false);
	D3dDevice->Clear(0, NULL, D3DCLEAR_TARGET, D3DCOLOR_ARGB(0, 0, 0, 0), 1.0f, 0);

	if (D3dDevice->BeginScene() >= 0)
	{
		ImGui::Render();
		ImGui_ImplDX9_RenderDrawData(ImGui::GetDrawData());
		D3dDevice->EndScene();
	}
	HRESULT result = D3dDevice->Present(NULL, NULL, NULL, NULL);

	if (result == D3DERR_DEVICELOST && D3dDevice->TestCooperativeLevel() == D3DERR_DEVICENOTRESET)
	{
		ImGui_ImplDX9_InvalidateDeviceObjects();
		D3dDevice->Reset(&d3dpp);
		ImGui_ImplDX9_CreateDeviceObjects();
	}
}

MSG Message = { NULL };
int Loop = 0;
void xMainLoop()
{
	static RECT old_rc;
	ZeroMemory(&Message, sizeof(MSG));

	while (Message.message != WM_QUIT)
	{
		if (PeekMessage(&Message, Window, 0, 0, PM_REMOVE))
		{
			TranslateMessage(&Message);
			DispatchMessage(&Message);
		}

		HWND hwnd_active = GetForegroundWindow();

		if (hwnd_active == hwnd) {
			HWND hwndtest = GetWindow(hwnd_active, GW_HWNDPREV);
			SetWindowPos(Window, hwndtest, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
		}

		
		
		
		if (GetAsyncKeyState(0x23) & 1)
			exit(8);

		RECT rc;
		POINT xy;

		ZeroMemory(&rc, sizeof(RECT));
		ZeroMemory(&xy, sizeof(POINT));
		GetClientRect(hwnd, &rc);
		ClientToScreen(hwnd, &xy);
		rc.left = xy.x;
		rc.top = xy.y;

		ImGuiIO& io = ImGui::GetIO();
		io.IniFilename = NULL;
		io.ImeWindowHandle = hwnd;
		io.DeltaTime = 1.0f / 60.0f;

		POINT p;
		GetCursorPos(&p);
		io.MousePos.x = p.x - xy.x;
		io.MousePos.y = p.y - xy.y;

		if (GetAsyncKeyState(VK_LBUTTON)) {
			io.MouseDown[0] = true;
			io.MouseClicked[0] = true;
			io.MouseClickedPos[0].x = io.MousePos.x;
			io.MouseClickedPos[0].x = io.MousePos.y;
		}
		else
			io.MouseDown[0] = false;

		if (rc.left != old_rc.left || rc.right != old_rc.right || rc.top != old_rc.top || rc.bottom != old_rc.bottom)
		{
			old_rc = rc;

			Width = rc.right;
			Height = rc.bottom;

			d3dpp.BackBufferWidth = Width;
			d3dpp.BackBufferHeight = Height;
			SetWindowPos(Window, (HWND)0, xy.x, xy.y, Width, Height, SWP_NOREDRAW);
			D3dDevice->Reset(&d3dpp);
		}
		render();
		
	}
	ImGui_ImplDX9_Shutdown();
	ImGui_ImplWin32_Shutdown();
	ImGui::DestroyContext();

	DestroyWindow(Window);
}

LRESULT CALLBACK WinProc(HWND hWnd, UINT Message, WPARAM wParam, LPARAM lParam)
{
	if (ImGui_ImplWin32_WndProcHandler(hWnd, Message, wParam, lParam))
		return true;

	switch (Message)
	{
	case WM_DESTROY:
		xShutdown();
		PostQuitMessage(0);
		exit(4);
		break;
	case WM_SIZE:
		if (D3dDevice != NULL && wParam != SIZE_MINIMIZED)
		{
			ImGui_ImplDX9_InvalidateDeviceObjects();
			d3dpp.BackBufferWidth = LOWORD(lParam);
			d3dpp.BackBufferHeight = HIWORD(lParam);
			HRESULT hr = D3dDevice->Reset(&d3dpp);
			if (hr == D3DERR_INVALIDCALL)
				IM_ASSERT(0);
			ImGui_ImplDX9_CreateDeviceObjects();
		}
		break;
	default:
		return DefWindowProc(hWnd, Message, wParam, lParam);
		break;
	}
	return 0;
}

void xShutdown()
{
	TriBuf->Release();
	D3dDevice->Release();
	p_Object->Release();

	DestroyWindow(Window);
	UnregisterClass(L"fgers", NULL);
}
