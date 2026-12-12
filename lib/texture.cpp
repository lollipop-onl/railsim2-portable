//	Copyright (c) 2002 Midikyou

#include "headers.h"
#include "../port/rs2_text.h"
#include "../port/rs2_font.h"
#include "debug.h"
#include "graphic.h"
#include "vertex.h"
#include "draw.h"
#include "texture.h"

//	内部グローバル
CTexList g_TexList;		//	テクスチャリスト

/*
 *	コンストラクタ
 */
CTexture::CTexture(){
	m_pTex = NULL;
	m_fCreate = FALSE;
}

/*
 *	デストラクタ
 */
CTexture::~CTexture(){
	Free();
}

/*
 *	読込み
 *
 *	strFile	: ファイル名（BMP, PNGなど）
 *	cTrans	: 透過色
 *	nMipLv	: ミップマップＬＶ
 */
BOOL CTexture::Load(LPCSTR strFile, D3DCOLOR cTrans, int nMipLv){
	Free();	//	既存なら解放
	if(!(m_pTex = g_TexList.Get(FALSE, strFile, cTrans, nMipLv))) return FALSE;
	m_pTex->GetLevelDesc(0, &m_desc);
	return TRUE;
}
//	リソース（ビットマップのみ）
BOOL CTexture::LoadResource(LPCSTR strRes, D3DCOLOR cTrans, int nMipLv){
	Free();	//	既存なら解放
	if(!(m_pTex = g_TexList.Get(TRUE, strRes, cTrans, nMipLv))) return FALSE;
	m_pTex->GetLevelDesc(0, &m_desc);
	return TRUE;
}

/*
 *	解放
 */
void CTexture::Free(){
	if(!m_pTex) return;
	if(m_fCreate){
		RELEASE(m_pTex);
	}else{
		m_fCreate = FALSE;
		g_TexList.Release(m_pTex);
		m_pTex = NULL;
	}
}

/*
 *	テクスチャの作成
 */
BOOL CTexture::Create(int w, int h){
	Free();	//	既存なら解放
	m_fCreate = TRUE;

	//	テクスチャの作成
	HRESULT hr;
	int texW = (int)powf(2, ceilf(logf(w)/logf(2)));
	int texH = (int)powf(2, ceilf(logf(h)/logf(2)));

	hr = sv3.pDev->CreateTexture(
		texW, texH, 1, 0, D3DFMT_A4R4G4B4,
		D3DPOOL_MANAGED, &m_pTex);
	if(FAILED(hr)) goto error;

	m_pTex->GetLevelDesc(0, &m_desc);	//	実際のテクスチャサイズを取得
#if 0
	Debug("Allocated Texture %d x %d.\n", m_desc.Width, m_desc.Height);
#endif

error:
	return SUCCEEDED(hr);
}

/*
 *	文字列を書き込む
 *
 *	str		: 文字列（TAB無効）
 *	font	: フォントハンドル
 */
BOOL CTexture::DrawInText(int x, int y, LPCSTR str,
	HFONT hFont, D3DCOLOR col, D3DCOLOR sdw, int w, int h){
	(void)hFont;
	return rs2_font_draw(m_pTex, x, y, str, col, sdw, w, h);
}

/*
 *	2D画像としてレンダリング
 *
 *	x, y	: 描画位置
 *	更新するデバイスパラメータ	: テクスチャ
 *
 *	※事前にライティングOFFにすること。
 */
void CTexture::Render(int x, int y){
	if(m_pTex){
		devSetTexture(0, m_pTex);
		TexMap2DRect(x, y, x+m_desc.Width, y+m_desc.Height);
	}
}

////////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////

/*
 *	コンストラクタ
 *
 *	※CMeshクラスからRelease()が呼ばれるのでデストラクタは不要
 */
CTexList::CTexList(){
	m_pList = NULL;
}
/*
 *	デストラクタ
 */
CTexList::~CTexList(){
	while(m_pList) Release(m_pList->pTex);
}

/*
 *	テクスチャをリストから検索し、なければロード
 */
LPTEX8 CTexList::Get(BOOL fRes, LPCSTR strName, D3DCOLOR cTrans, int nMipLv){
	//	リストからテクスチャーを検索
	TEXINFO *p = m_pList;

	//	ファイルならフルパスに変換
	char full[_MAX_PATH];
	if(!fRes){
		if(!_fullpath(full, strName, _MAX_PATH)) return NULL;
		strName = full;
	}

	if(!cTrans) cTrans = CheckTexTrans(strName);

	while(p){
		//	見つかれば参照カウンタを増やし、テクスチャを返す
		if(!rs2_text_icmp((PUCHAR)p->strName.c_str(), (PUCHAR)strName)
			&& p->cTrans==cTrans && p->nMipLv==nMipLv){
			//	Debug("[%s] is in texture-list.\n", strName); /*デバッグ*/
			p->nRef++;
			return p->pTex;
		}
		p = p->pNext;
	}
	//	見つからなければロード
	Debug("load(%s) ... ", strName);

	p = new TEXINFO;
	p->pTex = NULL;

	if(fRes ? FAILED(LOAD_TEXTURE_RES(&p->pTex, strName, cTrans, nMipLv))
		: FAILED(LOAD_TEXTURE(&p->pTex, strName, cTrans, nMipLv))){
		Debug("failed.\n");
		delete p;
		return NULL;
	}
	Debug("ok.\n");

	//	リストの先頭に追加、参照カウンタを設定する
	TEXINFO *q = m_pList;
	m_pList = p;
	p->pNext = q;
	p->strName = strName;
	p->nRef = 1;
	p->cTrans = cTrans;
	p->nMipLv = nMipLv;

	return p->pTex;
}

/*
 *	可能ならテクスチャを解放する
 */
void CTexList::Release(LPTEX8 pTex){
	//	テクスチャを検索
	TEXINFO *p = m_pList;
	TEXINFO *q = NULL;

	while(p){
		//	見つかれば参照カウンタを減らす
		if(p->pTex==pTex){
			p->nRef--;

			//	参照がなくなればテクスチャを解放、リストから外す
			if(p->nRef==0){
				Debug("release(%s)\n", p->strName.c_str());
				RELEASE(p->pTex);

				if(p==m_pList){
					//	リストの先頭
					m_pList = p->pNext;
					delete p;
				}else{
					//	途中
					q->pNext = p->pNext;
					delete p;
				}
			}
			break;
		}
		q = p;
		p = p->pNext;
	}
}

////////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////

/*
 *	テクスチャファイル名から透過色を求める
 */
D3DCOLOR CheckTexTrans(LPCSTR str){
	char *ptr = (char *)str, *sharp = NULL, *dot = NULL;
	while(*ptr){
		switch(*ptr){
		case '#':
			sharp = ptr;
			break;
		case '.':
			dot = ptr;
			break;
		case '\\':
		case '/':
			sharp = dot = NULL;
			break;
		}
		ptr = CharNext(ptr);
	}
	if(!sharp) return 0x00000000;
	if(!dot || dot<sharp) dot = ptr;
	int len = dot-sharp;
	if(len==2){
		switch(sharp[1]){
		case 'B': case 'b': return 0xff000000;
		case 'W': case 'w': return 0xffffffff;
		}
	}else if(len==9){
		unsigned int trans;
		if(sscanf(sharp+1, "%x", &trans)==1) return trans;
	}
	return 0x00000000;
}

/*
 *	文字列描画サイズの計算
 */
void CalcTextRect(int *w, int *h, LPCSTR str, HFONT hFont){
	(void)hFont;
	rs2_font_measure(str, *w, *h);
}
