#include "stdafx.h"
#include "Capture.h"
#include "CSkinPlugin.h"
#include "CSaveFile.h"
#include "CSceneryMode.h"
#include "CConfigMode.h"
#include "CVideoMode.h"
#include "port/rs2_capture.h"
#include <algorithm>

int g_VideoState = 0;				//	撮影状態
int g_VideoFrame = 0;				//	連番BMPフレーム番号
int g_PictureCount = 0;				//	スクリーンショットカウント
bool g_HidefCaptureFlag = false;	//	高解像度撮影フラグ
int g_HidefBufferSize = 512;		//	バッファサイズ
int g_HidefQuality = 4;				//	拡大倍率
float g_HidefLeft, g_HidefRight;	//	水平クリップ
float g_HidefBottom, g_HidefTop;	//	垂直クリップ

namespace {
Rs2CaptureFrame frame;
Rs2VideoCapture recording;

bool HidefCapture(CSceneryMode *scenerymode, Rs2CaptureFrame &image){
	D3DVIEWPORT8 viewport;
	sv3.pDev->GetViewport(&viewport);
	const MTX4 view = sv3.mtxView, inverse = sv3.mtxViewInv, projection = sv3.mtxProj;
	const MTX4 worldtoscreen = sv3.mtxWtoS, screentoworld = sv3.mtxStoW;
	g_HidefBufferSize = std::min(2048, std::max(sv3.width, sv3.height)*g_HidefQuality);
	const DWORD side = g_HidefBufferSize;
	const D3DVIEWPORT8 tile = {0, 0, side, side, 0, 1};
	g_HidefCaptureFlag = true;
	const bool saved = rs2_capture_supersample(image, sv3.width, sv3.height,
		g_HidefQuality, g_HidefBufferSize, [&](float left, float right, float bottom, float top){
			g_HidefLeft = left;
			g_HidefRight = right;
			g_HidefBottom = bottom;
			g_HidefTop = top;
			devSetState(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
			g_ConfigMode->SetTexFilter();
			// ApplyCamera needs the original aspect ratio before each square tile.
			scenerymode->ApplyCamera();
			sv3.pDev->SetViewport(&tile);
			g_SaveFile->RenderScene(false);
			sv3.pDev->EndScene();
			sv3.pDev->SetViewport(&viewport);
		});
	g_HidefCaptureFlag = false;
	sv3.mtxView = view;
	sv3.mtxViewInv = inverse;
	sv3.mtxProj = projection;
	sv3.mtxWtoS = worldtoscreen;
	sv3.mtxStoW = screentoworld;
	sv3.pDev->SetTransform(D3DTS_VIEW, &sv3.mtxView);
	sv3.pDev->SetTransform(D3DTS_PROJECTION, &sv3.mtxProj);
	return saved;
}

void CaptureError(){
	Debug("Capture failed.\n");
	if(g_Skin) g_Skin->Error();
}
}

void InitCapture(){
	g_VideoState = 0;
	g_VideoFrame = 0;
	g_PictureCount = 0;
	char capdir[RS2_PATH_MAX];
	if(rs2_path_join(capdir, sizeof(capdir), g_BaseDir, "Picture")) rs2_mkdir(capdir);
	if(rs2_path_join(capdir, sizeof(capdir), g_BaseDir, "Video")) rs2_mkdir(capdir);
	CountPicture();
	CountVideoBMP();
}

void ReleaseCaptureRS(){
	if(!recording.finish()) Debug("Video finalization failed.\n");
	g_VideoState = 0;
	frame = {};
}

void CountPicture(){
	rs2_capture_next(g_BaseDir, Rs2CaptureKind::Picture, g_PictureCount);
}

void CountVideoBMP(){
	rs2_capture_next(g_BaseDir, Rs2CaptureKind::Frame, g_VideoFrame);
}

void StartVideoCapture(){
	if(g_RSPV || g_VideoState || !g_VideoMode) return;
	if(!recording.begin(g_BaseDir, g_VideoMode->GetFormat()==1, g_VideoMode->GetDownsample())){
		CaptureError();
		return;
	}
	g_VideoState = 1;
	g_Skin->VideoStart();
}

void StopVideoCapture(){
	if(!g_VideoState) return;
	g_VideoState = 0;
	if(recording.finish()) g_Skin->VideoStop();
	else CaptureError();
}

/*
 *	ビデオの撮影
 */
void VideoCapture(
	int video,	//	ビデオ撮影モード (1: record, 2: paused, 4: photo mode)
	CSceneryMode *scenerymode	//	シーナリモード
){
	bool picture = false;
	if(GetKey(DIK_F12)==S_PUSH){
		if(g_RSPV || !CheckCtrl()) picture = true;
		else if(CheckShift()) StopVideoCapture();
		else StartVideoCapture();
	}
	const bool video_frame = !g_RSPV && g_VideoState && (video&1)
		&& (!(video&2) || !g_VideoMode->GetExceptPause())
		&& ((video&4) || !g_VideoMode->GetOnlyPhotoMode());
	if(!picture && !video_frame) return;
	if(picture) g_HidefQuality = g_VideoMode ? g_VideoMode->GetPictureQuality() : 1;
	const bool hidef = picture && g_HidefQuality>1 && scenerymode && !g_ConfigMode->GetStereo();
	if((video_frame || !hidef) && !rs2_capture_read(frame)){
		if(video_frame) StopVideoCapture();
		CaptureError();
		return;
	}
	if(picture){
		Rs2CaptureFrame photo;
		if((!hidef || HidefCapture(scenerymode, photo)) &&
			rs2_capture_bmp(g_BaseDir, Rs2CaptureKind::Picture, g_PictureCount, hidef ? photo : frame)){
			CountPicture();
			g_Skin->ScreenShot();
		}else CaptureError();
	}
	if(video_frame && !recording.append(frame, g_VideoFrame)){
		StopVideoCapture();
		CaptureError();
	}
}
