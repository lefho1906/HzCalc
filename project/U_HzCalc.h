//---------------------------------------------------------------------------

#ifndef U_HzCalcH
#define U_HzCalcH
//---------------------------------------------------------------------------
#include <System.Classes.hpp>
#include <Vcl.Controls.hpp>
#include <Vcl.StdCtrls.hpp>
#include <Vcl.Forms.hpp>
#include <Vcl.Grids.hpp>
#include <Vcl.Buttons.hpp>
#include <Vcl.ExtCtrls.hpp>
#include <REST.Client.hpp>
#include <REST.Types.hpp>
#include <Vcl.ComCtrls.hpp>
#include <Vcl.Dialogs.hpp>
#include <set>
#include <iostream>
#include <vector>
#include <map>
//---------------------------------------------------------------------------
struct TGrupoEstacao {
    String nomeEstacao;
    std::vector<double> hzPD; // ângulos HZ-PD em graus decimais
	std::vector<double> hzPI; // ângulos HZ-PI em graus decimais
    std::vector<double> dhPD;
	std::vector<double> dhPI;
};

int SerieAtual;  // número da série atual (1, 2 ou 3)
int TotalLinhas; // só pra controle interno

//---------------------------------------------------------------------------
class TForm1 : public TForm
{
__published:	// IDE-managed Components
	TStringGrid *StringGrid1;
	TPanel *Panel1;
	TBitBtn *BitBtn1;
	TBitBtn *BitBtn2;
	TBitBtn *BitBtn3;
	TComboBox *ComboBox1;
	TPageControl *PageControl1;
	TTabSheet *TabSheet1;
	TTabSheet *TabSheet2;
	TMemo *MemoResultados;
	TBitBtn *BitBtn4;
	TBitBtn *BitBtn5;
	TBitBtn *BitBtn6;
	TBitBtn *BitBtn7;
	TSaveDialog *SaveDialog1;
	TOpenDialog *OpenDialog1;
	void __fastcall StringGrid1DrawCell(TObject *Sender, System::LongInt ACol, System::LongInt ARow,
          TRect &Rect, TGridDrawState State);
	void __fastcall FormCreate(TObject *Sender);
	void __fastcall BitBtn1Click(TObject *Sender);
	void __fastcall BitBtn2Click(TObject *Sender);
	void __fastcall BitBtn3Click(TObject *Sender);
	void __fastcall StringGrid1SelectCell(TObject *Sender, System::LongInt ACol, System::LongInt ARow,
          bool &CanSelect);
	void __fastcall StringGrid1DblClick(TObject *Sender);
	void __fastcall ComboBox1Select(TObject *Sender);
	void __fastcall ComboBox1Exit(TObject *Sender);
	void __fastcall ComboBox1KeyDown(TObject *Sender, WORD &Key, TShiftState Shift);
	void __fastcall BitBtn4Click(TObject *Sender);
	void __fastcall BitBtn5Click(TObject *Sender);
	void __fastcall BitBtn6Click(TObject *Sender);
	void __fastcall BitBtn7Click(TObject *Sender);
private:	// User declarations
public:		// User declarations
	__fastcall TForm1(TComponent* Owner);
	void __fastcall StringGrid1ColumnMoved(TObject *Sender, int FromIndex, int ToIndex);
	std::vector<String> ListaPontos;
	void CarregarPontos();
	TRESTClient   *RESTClient;
	TRESTRequest  *RESTRequest;
	TRESTResponse *RESTResponse;
	int ComboCol, ComboRow;
	void __fastcall FinalizarEdicaoCombo();
};
//---------------------------------------------------------------------------
extern PACKAGE TForm1 *Form1;
//---------------------------------------------------------------------------
#endif
