//	Copyright (c) 2002 Midikyou

#include "headers.h"
#include "debug.h"
#include "frame.h"
#include "window.h"
#include "graphic.h"
#include "draw.h"
#include "texture.h"
#include "font.h"
#include "input.h"
#include "sound.h"
#include "wave.h"
#include "mesh.h"
#include "object.h"
#include "editbox.h"
#include "rs2_ime.h"
#include "rs2_text.h"
#include "../CStringTexture.h"
#include "rs2_float.h"
#include "../Const.h"
#include "../Macro.h"
#include "../SystemCover.h"
#include "../CSkinPlugin.h"

//	関数宣言
string EliminateTabAndCRLF(string);

//	内部定数
const int BLINK_FRAME = MAXFPS/2;	//	点滅間隔
const int BASE_MARGINX = 1;			//	編集領域余白

//	static メンバ
bool CEditBox::ms_Active = false;

namespace {

CEditBox *active_box;

// The Win32 CharNext/CharPrev stubs advance one byte even for CP932.
const char *NextChar(const char *p){
	if(!*p) return p;
	return p+(Is2ByteChar(*p) && p[1] ? 2 : 1);
}

const char *PrevChar(const char *start, const char *pos){
	const char *prev = start;
	for(const char *p = start; p<pos; p = NextChar(p)) prev = p;
	return prev;
}

int TextWidth(const string &text){
	int width, height;
	CalcTextRect(&width, &height, text.c_str(), NULL);
	return width;
}

}  // namespace

void CEditBox::Disable(){
	if(active_box) active_box->Release();
	ms_Active = false;
}

/*
 *	コンストラクタ
 */
CEditBox::CEditBox(){
	m_hImc = NULL;
//	m_pList = NULL;
	m_str = "";
	m_x = 0;
	m_y = 0;
	m_pos = m_selpos = 0;
	m_max = 80;
}

/*
 *	デストラクタ
 */
CEditBox::~CEditBox(){
	Release();
}

/*
 *	エディットボックス作成
 *
 *	x	: 表示開始 X 座標
 *	y	: 表示開始 Y 座標
 *	max	: 最大文字数
 *	imm : 0:不変, 1:ON, -1:OFF
 */
void CEditBox::Create(int x, int y, int w, int max, string pre, int imm){
	Release(imm);
	active_box = this;
	rs2_ime_start();
	ms_Active = true;
	m_hImc = (HIMC)1;
	if(imm) rs2_ime_set_open(imm>0);
	m_comp = "";
	pre = EliminateTabAndCRLF(pre);
	m_x = x;
	m_y = y;
	m_width = w;
	m_pos = pre.size();
	m_selpos = 0;
	m_max = max;
	m_str = pre;
	m_frame = 0;
	ClearCharQueue();
}

/*
 *	エディットボックス解放
 */
void CEditBox::Release(int imm){
	if(active_box!=this) return;
	active_box = NULL;
	rs2_ime_stop();
	ms_Active = false;
	if(m_hImc){
		if(imm) rs2_ime_set_open(imm>0);
		m_hImc = 0;
	}
}

BOOL CEditBox::IsFEPOpen(){
	return rs2_ime_is_open();
}

int CEditBox::GetFEPCursorPos(){
	return rs2_ime_get_composition_string_a(RS2_IME_GCS_CURSORPOS, NULL, 0);
}

/*
 *	入力チェック
 */
int CEditBox::ScanInput(){
	if(active_box!=this) return EDIT_PROC;
	static int rep;
	const bool was_composing = IsComp();
	m_comp = rs2_utf8_to_cp932_lossless(rs2_ime_composition_utf8());
	string input = EliminateTabAndCRLF(rs2_ime_take_commit_cp932());
	if(!input.empty()){
		// Limit the insertion itself so a full field keeps its existing suffix.
		const int room = m_max-(int)m_str.size()+abs(m_pos-m_selpos);
		const char *start = input.c_str(), *p = start;
		while(*p && NextChar(p)-start<=room) p = NextChar(p);
		if(p>start) AddString(input.substr(0, p-start));
	}
	// Enter or Escape used by the IME must not accept or cancel the dialog.
	if(was_composing || *rs2_ime_composition_utf8()){
		rep = 0;
		return EDIT_PROC;
	}
	if((GetKey(DIK_RETURN)|GetKey(DIK_NUMPADENTER))==S_PUSH) return EDIT_OK;
	if(GetKey(DIK_ESCAPE)==S_PUSH) return EDIT_CANCEL;
	if(CheckKeyDown()<0) return EDIT_PROC;
	int s;
	if((s = GetKey(DIK_BACK))>=S_PUSH){
		if(PickRepeat(&rep, s)) BackSpace();
	}else if((s = GetKey(DIK_DELETE))>=S_PUSH){
		if(PickRepeat(&rep, s)) DeleteChar();
	}else if((s = GetKey(DIK_LEFT))>=S_PUSH){
		if(PickRepeat(&rep, s)) MoveLeft();
	}else if((s = GetKey(DIK_RIGHT))>=S_PUSH){
		if(PickRepeat(&rep, s)) MoveRight();
	}else if(GetKey(DIK_HOME)==S_PUSH){
		MoveHead();
	}else if(GetKey(DIK_END)==S_PUSH){
		MoveLast();
	}else if(CheckCtrl() && GetKey(DIK_A)==S_PUSH){
		SelectAll();
	}else if(CheckCtrl() && GetKey(DIK_X)==S_PUSH){
		ClipCut();
	}else if(CheckCtrl() && GetKey(DIK_C)==S_PUSH){
		ClipCopy();
	}else if(CheckCtrl() && GetKey(DIK_V)==S_PUSH){
		ClipPaste();
	}else{
		int c;
		while((c = DequeueChar()))
			if(IsPrintChar(c) && (m_selpos!=m_pos || m_str.size()<m_max)) AddChar(c);
	}
	return EDIT_PROC;
}

/*
 *	レンダリング
 */
void CEditBox::Render(){
	devSetTexture(0, NULL);
	ms_Active = true;
	auto &skin = g_Skin->m_EditCtrlData;
	const int begin = IsComp() ? std::min(m_pos, m_selpos) : m_pos;
	const int end = IsComp() ? std::max(m_pos, m_selpos) : m_pos;
	const string prefix = m_str.substr(0, begin);
	const string suffix = m_str.substr(end);
	const int caret = m_x+TextWidth(prefix);
	const int tail = caret+TextWidth(m_comp);
	const int width = std::max(m_width, tail-m_x+TextWidth(suffix)+FONT_WIDTH);
	Grad2DRect(m_x-BASE_MARGINX, m_y, m_x+width+BASE_MARGINX, m_y+FONT_HEIGHT,
		skin.m_EditBaseColor);
	rs2_ime_set_position(tail, m_y, FONT_HEIGHT);
	if(IsComp()){
		g_StrTex->RenderLeft(m_x, m_y, skin.m_EditFontColor, 0, prefix.c_str());
		g_StrTex->RenderLeft(caret, m_y, skin.m_ConvertFontColor, 0, m_comp.c_str());
		g_StrTex->RenderLeft(tail, m_y, skin.m_EditFontColor, 0, suffix.c_str());
		Draw2DLine(caret, m_y+FONT_HEIGHT-1, tail, m_y+FONT_HEIGHT-1, skin.m_ConvertClauseColor[0]);
	}else{
		if(m_selpos!=m_pos){
			const int sel = m_x+TextWidth(m_str.substr(0, m_selpos));
			Grad2DRect(std::min(sel, caret), m_y, std::max(sel, caret), m_y+FONT_HEIGHT,
				skin.m_SelectedBaseColor);
		}
		g_StrTex->RenderLeft(m_x, m_y, skin.m_EditFontColor, 0, m_str.c_str());
		DrawCaret();
	}
}

/*
 *	キャレット表示
 */
void CEditBox::DrawCaret(){
	m_frame = (m_frame+1)%BLINK_FRAME;
	if(m_frame<BLINK_FRAME/2){
		int tx = m_x+TextWidth(m_str.substr(0, m_pos)), ty = m_y+FONT_HEIGHT-2;
		Draw2DLine(tx, ty, tx+FONT_WIDTH, ty, g_Skin->m_EditCtrlData.m_ConvertFontColor);
		Draw2DLine(tx, ty+1, tx+FONT_WIDTH, ty+1, g_Skin->m_EditCtrlData.m_ConvertFontColor);
	}
}

/*
 *	キャレット位置から1文字前を消す
 */
void CEditBox::BackSpace(){
	if(!DeleteSelected()){
		//	現在位置が 2 文字目以降
		if(m_pos>0){
			char *s = (char *)m_str.c_str();
			int j = PrevChar(s, s+m_pos)-s;
			m_str.erase(j, m_pos-j);
			m_selpos = m_pos = j;
		}
		m_frame = BLINK_FRAME/5;
	}else{
		DeleteSelected();
	}
}

/*
 *	キャレット位置の文字を消す
 */
void CEditBox::DeleteChar(){
	if(!DeleteSelected()){
		if(m_pos<m_str.size()){
			char *s = (char *)m_str.c_str();
			int j = NextChar(s+m_pos)-s;
			m_str.erase(m_pos, j-m_pos);
		}
	}
	m_frame = BLINK_FRAME/5;
}

/*
 *	選択された文字列を消す
 */
bool CEditBox::DeleteSelected(){
	if(m_pos<m_selpos){
		m_str.erase(m_pos, m_selpos-m_pos);
		m_selpos = m_pos;
	}else if(m_selpos<m_pos){
		m_str.erase(m_selpos, m_pos-m_selpos);
		m_pos = m_selpos;
	}else{
		return false;
	}
	return true;
}

/*
 *	選択された文字列を取得
 */
string CEditBox::GetSelected(){
	const char *s = m_str.c_str();
	if(m_pos<m_selpos) return string(s+m_pos, s+m_selpos);
	else if(m_selpos<m_pos) return string(s+m_selpos, s+m_pos);
	else return "";
}

/*
 *	キャレット位置に文字を追加
 *
 *	c		: 文字
 */
void CEditBox::AddChar(char c){
	DeleteSelected();
	m_str.insert(m_str.begin()+m_pos, c);
	m_selpos = ++m_pos;
	m_frame = BLINK_FRAME/5;
}

/*
 *	キャレット位置に文字列を追加
 *
 *	s		: 文字列
 */
void CEditBox::AddString(string s){
	DeleteSelected();
	ClearCharQueue();
	m_str.insert(m_str.begin()+m_pos, s.begin(), s.end());
	m_selpos = m_pos += s.size();
	Clip();
	m_frame = BLINK_FRAME/5;
}

/*
 *	クリップボードに切り取り
 */
void CEditBox::ClipCut(){
	if(m_selpos==m_pos) return;
	ClipCopy();
	DeleteSelected();
	m_frame = BLINK_FRAME/5;
}

/*
 *	クリップボードにコピー
 */
void CEditBox::ClipCopy(){
	if(m_selpos==m_pos) return;
	HGLOBAL hText;
	string sel = GetSelected();
	hText = GlobalAlloc(GMEM_DDESHARE | GMEM_MOVEABLE, sel.size()+1);
	lstrcpy((char *)GlobalLock(hText), sel.c_str());
	GlobalUnlock(hText);
	OpenClipboard(svw.hWnd);
	EmptyClipboard();
	SetClipboardData(CF_TEXT, hText);
	CloseClipboard();
}

/*
 *	クリップボードから貼り付け
 */
void CEditBox::ClipPaste(){
	OpenClipboard(svw.hWnd);
	HANDLE hText = GetClipboardData(CF_TEXT);
	if(!hText) return;
	string s = EliminateTabAndCRLF((char *)GlobalLock(hText));
	GlobalUnlock(hText);
	CloseClipboard();
	DeleteSelected();
	ClearCharQueue();
	m_str.insert(m_str.begin()+m_pos, s.begin(), s.end());
	m_selpos = m_pos += s.size();
	Clip();
	m_frame = BLINK_FRAME/5;
}

/*
 *	キャレットを左に移動
 */
void CEditBox::MoveLeft(){
	char *s = (char *)m_str.c_str();
	if(m_pos>0) m_pos = PrevChar(s, s+m_pos)-s;
	if(!CheckShift()) m_selpos = m_pos;
	m_frame = BLINK_FRAME/5;
}

/*
 *	キャレットを右に移動
 */
void CEditBox::MoveRight(){
	char *s = (char *)m_str.c_str();
	if(m_pos<m_str.size()) m_pos = NextChar(s+m_pos)-s;
	if(!CheckShift()) m_selpos = m_pos;
	m_frame = BLINK_FRAME/5;
}

/*
 *	キャレットを先頭に移動
 */
void CEditBox::MoveHead(){
	m_pos = 0;
	if(!CheckShift()) m_selpos = m_pos;
	m_frame = BLINK_FRAME/5;
}

/*
 *	キャレットを最後尾に移動
 */
void CEditBox::MoveLast(){
	m_pos = m_str.size();
	if(!CheckShift()) m_selpos = m_pos;
	m_frame = BLINK_FRAME/5;
}

/*
 *	全て選択
 */
void CEditBox::SelectAll(){
	m_selpos = 0;
	m_pos = m_str.size();
	m_frame = BLINK_FRAME/5;
}

/*
 *	文字数制限
 */
void CEditBox::Clip(){
	int size = m_str.size(), i;
	if(size<=m_max) return;
	char *s = (char *)m_str.c_str();

	//	全角文字の整合性をチェックしながら消していく
	for(i = size; i>m_max;){
		int j = PrevChar(s, s+i)-s;
		m_str.erase(j, i-j);
		i = j;
	}
	size = m_str.size();
	if(m_pos>size) m_selpos = m_pos = size;
}

////////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////

/*
 *	タブと改行を削除
 */
string EliminateTabAndCRLF(string s){
	char *ptr = (char *)s.c_str();
	for(; *ptr; ptr = CharNext(ptr)){
		if(*ptr=='\t') *ptr = ' ';
		else if(*ptr=='\n' || *ptr=='\r') return string(s.begin(), s.begin()+(ptr-s.c_str()));
	}
	return s;
}

/*
 *	ファイル選択ダイアログ
 *
 *	file	: ファイル名格納先
 *	len		: ファイル名の最大文字数
 *	def		: 定義("text file" 等、任意）
 *	ext		: 拡張子
 *	flag	: TRUE = 書込み、FALSE = 読込み
 *
 *	戻り値: TRUE = 選択成功, FALSE = キャンセル、失敗
 */
BOOL SelectFile(char *file, int len, const char *def, const char *ext, int flag){
	OPENFILENAME ofn;
	char filter[256];

	memset(&ofn, 0, sizeof(OPENFILENAME));
	memset(file, 0, sizeof(file));
	wsprintf(filter, "%s (*.%s)\t*.%s\t\t", def, ext, ext);

	for(int i = 0;i<256;i++){
		if(filter[i]=='\t') filter[i] = '\0';
	}
	ofn.lStructSize = sizeof(OPENFILENAME);
	ofn.hwndOwner = svw.hWnd;
	ofn.lpstrFilter = filter;
	ofn.nFilterIndex = 0;
	ofn.lpstrDefExt = ext;
	ofn.nMaxFile = len;
	ofn.lpstrFile = file;

	BOOL ret;

	if(flag){
		ofn.Flags = OFN_OVERWRITEPROMPT|OFN_HIDEREADONLY;
		ret = GetSaveFileName(&ofn);
	}else{
		ofn.Flags = OFN_FILEMUSTEXIST|OFN_HIDEREADONLY;
		ret = GetOpenFileName(&ofn);
	}
	return ret;
}
