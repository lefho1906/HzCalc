//---------------------------------------------------------------------------
#include <vcl.h>
#pragma hdrstop
#include "U_HzCalc.h"
//---------------------------------------------------------------------------
#pragma package(smart_init)
#pragma resource "*.dfm"
TForm1 *Form1;

// Cores do tema
const TColor COR_HEADER_PRINCIPAL = (TColor)0x00D0D0D0;
const TColor COR_HEADER_GRUPO     = (TColor)0x00D0D0D0;
const TColor COR_HEADER_SUB       = (TColor)0x00D0D0D0;
const TColor COR_TEXTO_CLARO      = clBlack;
const TColor COR_BORDA            = (TColor)0x00D0D0D0;

//---------------------------------------------------------------------------
__fastcall TForm1::TForm1(TComponent* Owner)
    : TForm(Owner)
{
}
//---------------------------------------------------------------------------
// FUNÇÕES AUXILIARES
// Converte GMS (graus, minutos, segundos) para graus decimais
static double GMSparaDecimal(double graus, double min, double seg)
{
    return graus + (min / 60.0) + (seg / 3600.0);
}
//---------------------------------------------------------------------------
// Converte graus decimais de volta para GMS
static void DecimalParaGMS(long double decimal, int &graus, int &min, long double &seg)
{
    // Graus
    graus = (int)decimal;

	// Minutos
    long double restoMin = (decimal - graus) * 60.0L;
    min = (int)restoMin;

    // Segundos
    seg = (restoMin - min) * 60.0L;

    seg = roundl(seg * 100.0L) / 100.0L;

    if (seg >= 60.0L) {
        seg -= 60.0L;
        min += 1;
    }

    if (min >= 60) {
        min -= 60;
        graus += 1;
    }
}
//---------------------------------------------------------------------------
// Calcula média de um vetor
static double Media(const std::vector<double> &v)
{
    if (v.empty()) return 0.0;
    double soma = 0;
    for (double x : v) soma += x;
    return soma / v.size();
}
//---------------------------------------------------------------------------
// Calcula desvio padrão
static double DesvioPadrao(const std::vector<double> &v)
{
	if (v.size() < 2) return 0.0;
	double media = Media(v);
	double soma  = 0;
	for (double x : v) soma += (x - media) * (x - media);
	return sqrt(soma / (v.size() - 1)); // DP amostral
}
//---------------------------------------------------------------------------
void __fastcall TForm1::FormCreate(TObject *Sender)
{
    SerieAtual = 1;
	StringGrid1->Cells[0][2] = "1";
	StringGrid1->Cells[0][3] = "";

	StringGrid1->FixedRows   = 2;
    StringGrid1->ColCount    = 14;
	StringGrid1->RowCount    = 4; // linhas de dados
    StringGrid1->FixedCols   = 0;
    StringGrid1->DoubleBuffered = true;
    StringGrid1->Options     = StringGrid1->Options << goRowSizing;

	// Altura das linhas de cabeçalho
    StringGrid1->RowHeights[0] = 26;
    StringGrid1->RowHeights[1] = 22;

    // Larguras personalizadas por coluna
    int larguras[] = {50, 100, 90, 60, 60, 100, 55, 55, 55, 70, 55, 55, 55, 70};
    for (int i = 0; i < 14; i++)
        StringGrid1->ColWidths[i] = larguras[i];

    // Sub-títulos (linha 1)
    StringGrid1->Cells[6][1]  = "GG";
    StringGrid1->Cells[7][1]  = "MM";
    StringGrid1->Cells[8][1]  = "SS";
    StringGrid1->Cells[9][1]  = "dH (m)";
    StringGrid1->Cells[10][1] = "GG";
    StringGrid1->Cells[11][1] = "MM";
    StringGrid1->Cells[12][1] = "SS";
	StringGrid1->Cells[13][1] = "dH (m)";

	StringGrid1->Options = StringGrid1->Options << goColSizing;
	StringGrid1->Options = StringGrid1->Options << goRowSizing;
	StringGrid1->Options = StringGrid1->Options << goColSizing << goRowSizing;

	// Série 1 já escrita na coluna 0
    StringGrid1->Cells[0][2] = "1";
	StringGrid1->Cells[0][3] = "";  // segunda linha do par fica vazia

    RESTClient           = new TRESTClient(this);
    RESTClient->BaseURL  = "https://campusmap.ufpr.br/topocalc/redetopografica/";

    RESTRequest          = new TRESTRequest(this);
    RESTRequest->Client  = RESTClient;
    RESTRequest->Method  = TRESTRequestMethod::rmGET;

    RESTResponse         = new TRESTResponse(this);
    RESTRequest->Response = RESTResponse;

    // Cria ComboBox flutuante
	ComboBox1          = new TComboBox(this);
	ComboBox1->Parent  = StringGrid1;
	ComboBox1->Visible = false;
	ComboBox1->Style   = csDropDownList;

	ComboBox1->OnChange = ComboBox1Select;
    ComboBox1->OnExit    = ComboBox1Exit;    // Para quando clicar fora
	ComboBox1->OnKeyDown = ComboBox1KeyDown; // Para o "Enter" ou "Esc"

    // Busca os pontos automaticamente
    CarregarPontos();
}
//---------------------------------------------------------------------------
void __fastcall TForm1::StringGrid1ColumnMoved(TObject *Sender, int FromIndex, int ToIndex)
{
    StringGrid1->Invalidate(); // Força redesenho completo
}
//---------------------------------------------------------------------------
// Função auxiliar: desenha texto centralizado com antialiasing
static void DesenhaTexto(TCanvas *canvas, const String &texto,
                          TRect rect, TColor corFundo, TColor corTexto,
                          bool negrito = true, int tamanhoFonte = 9)
{
    canvas->Brush->Color = corFundo;
    canvas->FillRect(rect);

	canvas->Font->Name    = "Segoe UI";
	canvas->Font->Size    = tamanhoFonte;
	canvas->Font->Color   = corTexto;
	canvas->Font->Style   = negrito ? TFontStyles() << fsBold : TFontStyles();

	DrawText(canvas->Handle, texto.t_str(), -1, &rect,
			 DT_SINGLELINE | DT_CENTER | DT_VCENTER | DT_END_ELLIPSIS);
}
//---------------------------------------------------------------------------
// Função auxiliar: desenha borda fina apenas nas arestas da célula mesclada
static void DesenhaBorda(TCanvas *canvas, TRect rect, TColor corBorda, int espessura = 1)
{
	canvas->Pen->Color = corBorda;
	canvas->Pen->Width = espessura;
	canvas->Pen->Style = psSolid;

	// Borda externa com cantos retos
	canvas->MoveTo(rect.Left,      rect.Top);
	canvas->LineTo(rect.Right - 1, rect.Top);
	canvas->LineTo(rect.Right - 1, rect.Bottom - 1);
	canvas->LineTo(rect.Left,      rect.Bottom - 1);
	canvas->LineTo(rect.Left,      rect.Top);
}
//---------------------------------------------------------------------------
void __fastcall TForm1::StringGrid1DrawCell(TObject *Sender, int ACol, int ARow,
											 TRect &Rect, TGridDrawState State)
{
	TStringGrid *grid   = static_cast<TStringGrid*>(Sender);
	TCanvas     *canvas = grid->Canvas;

	// Função auxiliar para pegar o Rect total de um grupo de colunas/linhas
	// mesmo que algumas estejam fora da tela (Off-screen)
	auto GetGroupRect = [&](int colStart, int rowStart, int colEnd, int rowEnd) -> TRect {
		int left = grid->ColWidths[0];
		for (int c = 0; c < colStart; c++)
			left += grid->ColWidths[c];

		// Calcula Right somando até colEnd
		int right = left;
		for (int c = colStart; c <= colEnd; c++)
			right += grid->ColWidths[c];

		// Calcula Top somando alturas das linhas anteriores
		int top = 0;
		for (int r = 0; r < rowStart; r++)
			top += grid->RowHeights[r];

		// Calcula Bottom
		int bottom = top;
		for (int r = rowStart; r <= rowEnd; r++)
			bottom += grid->RowHeights[r];

		// Ajusta pelo scroll horizontal atual do grid
		int scrollOffset = 0;
		for (int c = grid->FixedCols; c < grid->LeftCol; c++)
			scrollOffset += grid->ColWidths[c];

		left  -= scrollOffset;
		right -= scrollOffset;

		return TRect(left, top, right, bottom);
	};

	// -----------------------------------------------------------------------
	// 1. CABEÇALHO (LINHAS 0 E 1)
	// -----------------------------------------------------------------------
	if (ARow < 2) {
		// --- COLUNAS 0 a 5: MESCLAGEM VERTICAL (Linha 0 + Linha 1) ---
		if (ACol <= 5) {
			canvas->Brush->Color = COR_HEADER_PRINCIPAL;
			canvas->FillRect(Rect);

			// Calcula o Retângulo TOTAL (Linha 0 + Linha 1)
			TRect rTotal = grid->CellRect(ACol, 0);
			rTotal.Bottom = grid->CellRect(ACol, 1).Bottom;

			String titulos[] = {L"SÉRIE", L"PONTO\n A RÉ", L"ESTAÇÃO",
								L"hi (m)", L"hp (m)", L"PONTO\n A VANTE"};

			DesenhaTexto(canvas, titulos[ACol], rTotal, COR_HEADER_PRINCIPAL, COR_TEXTO_CLARO, true, 8);
			DesenhaBorda(canvas, rTotal, COR_BORDA);
			return;
		}

		// --- COLUNAS 6 a 13: LINHA 0 (GRUPOS HZ) ---
		if (ARow == 0) {
			int cIni = (ACol <= 9) ? 6 : 10;
			int cFim = (ACol <= 9) ? 9 : 13;
			String txt = (ACol <= 9) ? L"HZ - PD (I)" : L"HZ - PI (II)";

			canvas->Brush->Color = COR_HEADER_GRUPO;
			canvas->FillRect(Rect);

			TRect rGrupo = grid->CellRect(cIni, 0);
			rGrupo.Right = grid->CellRect(cFim, 0).Right;

			if (rGrupo.Width() <= 0) rGrupo = Rect;

			DesenhaTexto(canvas, txt, rGrupo, COR_HEADER_GRUPO, COR_TEXTO_CLARO, true, 9);
			DesenhaBorda(canvas, rGrupo, COR_BORDA);
			return;
		}

		// --- COLUNAS 6 a 13: LINHA 1 (SUB-TÍTULOS) ---
		if (ARow == 1 && ACol >= 6) {
			DesenhaTexto(canvas, grid->Cells[ACol][1], Rect, COR_HEADER_SUB, COR_TEXTO_CLARO, true, 8);
			DesenhaBorda(canvas, Rect, COR_BORDA);
			return;
		}
	}

	// -----------------------------------------------------------------------
	// 2. LINHAS DE DADOS (ARow >= 2)
	// -----------------------------------------------------------------------
	if (ARow >= 2) {
        bool isPrimeira = ((ARow - 2) % 2 == 0);

		auto DesenhacelulaBloqueada = [&](TRect r) {
			canvas->Brush->Color = (TColor)0x00D0D0D0;
			canvas->FillRect(r);
			canvas->Font->Color = clGray;
			canvas->Font->Style = TFontStyles();
			canvas->Font->Size  = 8;
			DrawText(canvas->Handle, L"--", -1, &r, DT_SINGLELINE | DT_CENTER | DT_VCENTER);

			canvas->Pen->Color = (TColor)clSilver;
			canvas->Brush->Style = bsClear;
			canvas->Rectangle(r.Left, r.Top, r.Right, r.Bottom);
		};

		if (ACol == 1 && !isPrimeira) { DesenhacelulaBloqueada(Rect); return; }
		if (ACol == 5 && isPrimeira)  { DesenhacelulaBloqueada(Rect); return; }
	}
}
//---------------------------------------------------------------------------
void __fastcall TForm1::BitBtn1Click(TObject *Sender)
{
    int novaLinha = StringGrid1->RowCount;
    StringGrid1->RowCount = novaLinha + 2;

    // Limpa as novas células
    for (int c = 0; c < StringGrid1->ColCount; c++) {
        StringGrid1->Cells[c][novaLinha]     = "";
        StringGrid1->Cells[c][novaLinha + 1] = "";
    }

    // Usa a série ATUAL
    StringGrid1->Cells[0][novaLinha] = IntToStr(SerieAtual);

    StringGrid1->Row = novaLinha;
    StringGrid1->Invalidate();
}
//---------------------------------------------------------------------------
void __fastcall TForm1::BitBtn2Click(TObject *Sender)
{
    for (int r = 2; r < StringGrid1->RowCount; r++)
        for (int c = 0; c < StringGrid1->ColCount; c++)
            StringGrid1->Cells[c][r] = "";

    SerieAtual = 1;
    StringGrid1->RowCount = 4;
    StringGrid1->Cells[0][2] = "1";
    StringGrid1->Invalidate();
}
//---------------------------------------------------------------------------
void __fastcall TForm1::BitBtn3Click(TObject *Sender)
{
    if (StringGrid1->RowCount <= 4) return;

    int ultima    = StringGrid1->RowCount - 1;
    int penultima = StringGrid1->RowCount - 2;

    for (int col = 0; col < StringGrid1->ColCount; col++) {
        StringGrid1->Cells[col][ultima]    = "";
        StringGrid1->Cells[col][penultima] = "";
    }

    StringGrid1->RowCount = StringGrid1->RowCount - 2;

    // Recalcula SerieAtual com base na última linha
    if (StringGrid1->RowCount > 2) {
        int ultimaLinhaDados = StringGrid1->RowCount - 2;
        // Pega o valor da última série no grid
        String s = StringGrid1->Cells[0][ultimaLinhaDados].Trim();
        SerieAtual = StrToIntDef(s, 1);
    } else {
        SerieAtual = 1;
    }

    StringGrid1->Invalidate();
}
//---------------------------------------------------------------------------
void __fastcall TForm1::StringGrid1SelectCell(TObject *Sender, System::LongInt ACol,
      System::LongInt ARow, bool &CanSelect)
{
    if (ComboBox1->Visible)
		FinalizarEdicaoCombo();

	if (ARow < 2) {
		StringGrid1->Options = StringGrid1->Options >> goEditing;
		return;
	}

    bool isPrimeira = ((ARow - 2) % 2 == 0);

	// Bloqueia as células com "--"
    bool isBloqueada = (ACol == 1 && !isPrimeira) ||
					   (ACol == 5 &&  isPrimeira) ||
					   (ACol ==0);

	if (isBloqueada)
		StringGrid1->Options = StringGrid1->Options >> goEditing;
	else
		StringGrid1->Options = StringGrid1->Options << goEditing;
}
//---------------------------------------------------------------------------
void TForm1::CarregarPontos()
{
    ListaPontos.clear();

	RESTRequest->ExecuteAsync([=]() {
        try {
			if (RESTResponse->StatusCode != 200)
                throw Exception("Erro: " + RESTResponse->StatusText);

            std::unique_ptr<TStringList> linhas(new TStringList());
            std::unique_ptr<TStringList> colunas(new TStringList());
            colunas->Delimiter = ';';
            colunas->StrictDelimiter = true;
            linhas->Text = RESTResponse->Content;

            std::set<String> idsVistos;

            for (int i = 0; i < linhas->Count; i++)
            {
                String line = linhas->Strings[i].Trim();
                if (line.IsEmpty()) continue;

                colunas->DelimitedText = line;
                if (colunas->Count > 19)
                {
                    String id = colunas->Strings[1];
					if (idsVistos.find(id) == idsVistos.end())
					{
						idsVistos.insert(id);
						ListaPontos.push_back(id); // só o id
					}
				}
			}
		}
		catch (const Exception &e) {
			ShowMessage("Erro ao carregar pontos: " + e.Message);
		}
	}, true);
}
//---------------------------------------------------------------------------
void __fastcall TForm1::StringGrid1DblClick(TObject *Sender)
{
    int col = StringGrid1->Col;
    int row = StringGrid1->Row;

    if (row < 2) return;

    bool isPrimeira  = ((row - 2) % 2 == 0);

    // Bloqueios: Ré só na 1ª linha, Vante só na 2ª linha
    bool isBloqueada = (col == 1 && !isPrimeira) || (col == 5 && isPrimeira);

    // Agora permitimos colunas 1, 2 e 5
    if ((col != 1 && col != 2 && col != 5) || isBloqueada)
		return;

	if (ListaPontos.empty()) {
		ShowMessage("Nenhum ponto carregado!");
        return;
	}

	StringGrid1->Options = StringGrid1->Options >> goEditing;

	ComboCol = col;
	ComboRow = row;

	TRect r = StringGrid1->CellRect(col, row);
	ComboBox1->SetBounds(r.Left, r.Top, r.Width(), r.Height());

	ComboBox1->Items->Clear();
	for (const auto &id : ListaPontos)
		ComboBox1->Items->Add(id);

	int idx = ComboBox1->Items->IndexOf(StringGrid1->Cells[col][row]);
	ComboBox1->ItemIndex = (idx >= 0) ? idx : -1;

	ComboBox1->Visible = true;
	ComboBox1->BringToFront();
	ComboBox1->SetFocus();
	ComboBox1->DroppedDown = true;
}
//---------------------------------------------------------------------------
void __fastcall TForm1::FinalizarEdicaoCombo()
{
    if (ComboBox1->Visible) {
		// 1. Força a lista do ComboBox a fechar
        if (ComboBox1->DroppedDown) {
            ComboBox1->DroppedDown = false;
        }

        // 2. Pega o valor
        String novoValor = "";
        if (ComboBox1->ItemIndex != -1) {
            novoValor = ComboBox1->Items->Strings[ComboBox1->ItemIndex];
        }

        // 3. Esconde o combo para não atrapalhar o desenho do Grid
        ComboBox1->Visible = false;

        if (novoValor != "") {
            // 4. Aplica na célula onde o usuário clicou
            StringGrid1->Cells[ComboCol][ComboRow] = novoValor;

            // 5. SINCRONISMO: Se for a Coluna 2 (Estação), aplica na linha parceira
            if (ComboCol == 2) {
                // Lógica de par: 2-3, 4-5, 6-7...
                int rIrma = ((ComboRow - 2) % 2 == 0) ? ComboRow + 1 : ComboRow - 1;

                if (rIrma >= 2 && rIrma < StringGrid1->RowCount) {
                    StringGrid1->Cells[2][rIrma] = novoValor;
                }
            }
        }

        // 6. Tira o Grid do modo de edição e força o redesenho visual
        StringGrid1->EditorMode = false;
        StringGrid1->SetFocus();

        // Repaint() redesenha todas as células (incluindo a irmã que mudou via código)
        StringGrid1->Repaint();
    }
}
//---------------------------------------------------------------------------
void __fastcall TForm1::ComboBox1Select(TObject *Sender)
{
	ComboBox1->DroppedDown = false;
	FinalizarEdicaoCombo();
}
//---------------------------------------------------------------------------
void __fastcall TForm1::ComboBox1Exit(TObject *Sender)
{
	FinalizarEdicaoCombo();
}
//---------------------------------------------------------------------------
void __fastcall TForm1::ComboBox1KeyDown(TObject *Sender, WORD &Key, TShiftState Shift)

{
	if (Key == VK_RETURN) {
		FinalizarEdicaoCombo();
	} else if (Key == VK_ESCAPE) {
		ComboBox1->Visible = false;
		StringGrid1->SetFocus();
	}
}
//---------------------------------------------------------------------------
void __fastcall TForm1::BitBtn4Click(TObject *Sender)
{
	MemoResultados->Clear();
    double somaMedias = 0.0;
	int totalAngulos = 0;
	double media;

	// map<nomeEstacao, vector de HZ_est por série>
	std::map<String, std::vector<double>> hzPorEstacao;
	// Mantém a ordem de inserção das estações
	std::vector<String> ordemEstacoes;

    // Percorre os pares de linhas
	for (int row = 2; row < StringGrid1->RowCount; row += 2) {
		if (row + 1 >= StringGrid1->RowCount) break;

		String estacao = StringGrid1->Cells[2][row].Trim();
        if (estacao.IsEmpty()) continue;

		// --- Lê PD e PI da Ré (1ª linha) ---
		double ggPD_re = StrToFloatDef(StringGrid1->Cells[6][row].Trim(),  -1);
        double mmPD_re = StrToFloatDef(StringGrid1->Cells[7][row].Trim(),   0);
		double ssPD_re = StrToFloatDef(StringGrid1->Cells[8][row].Trim(),   0);

		double ggPI_re = StrToFloatDef(StringGrid1->Cells[10][row].Trim(), -1);
		double mmPI_re = StrToFloatDef(StringGrid1->Cells[11][row].Trim(),  0);
		double ssPI_re = StrToFloatDef(StringGrid1->Cells[12][row].Trim(),  0);

        // --- Lê PD e PI da Vante (2ª linha) ---
		double ggPD_va = StrToFloatDef(StringGrid1->Cells[6][row+1].Trim(),  -1);
        double mmPD_va = StrToFloatDef(StringGrid1->Cells[7][row+1].Trim(),   0);
        double ssPD_va = StrToFloatDef(StringGrid1->Cells[8][row+1].Trim(),   0);

		double ggPI_va = StrToFloatDef(StringGrid1->Cells[10][row+1].Trim(), -1);
        double mmPI_va = StrToFloatDef(StringGrid1->Cells[11][row+1].Trim(),  0);
		double ssPI_va = StrToFloatDef(StringGrid1->Cells[12][row+1].Trim(),  0);

        // Verifica se tem dados suficientes
		if (ggPD_re < 0 || ggPI_re < 0 || ggPD_va < 0 || ggPI_va < 0)
            continue;

		// --- Calcula HZ Ré e HZ Vante ---
		double pd_re = GMSparaDecimal(ggPD_re, mmPD_re, ssPD_re);
        double pi_re = GMSparaDecimal(ggPI_re, mmPI_re, ssPI_re);
		long double hz_re = (pd_re + (pi_re - 180.0L)) / 2.0L;

		double pd_va = GMSparaDecimal(ggPD_va, mmPD_va, ssPD_va);
		double pi_va = GMSparaDecimal(ggPI_va, mmPI_va, ssPI_va);
		long double hz_va = (pd_va + (pi_va - 180.0L)) / 2.0L;

        // --- HZ da estação = Vante - Ré ---
		long double hz_est = hz_va - hz_re;

        // Garante que fique entre 0 e 360
		if (hz_est < 0)   hz_est += 360.0;
		if (hz_est >= 360) hz_est -= 360.0;

		// Agrupa por estação
		if (hzPorEstacao.find(estacao) == hzPorEstacao.end())
			ordemEstacoes.push_back(estacao); // mantém ordem

		hzPorEstacao[estacao].push_back((double)hz_est);
	}

	// --- Exibe resultados ---
	if (hzPorEstacao.empty()) {
		MemoResultados->Lines->Add("Nenhum dado encontrado.");
		return;
	}

	for (const String &estacao : ordemEstacoes) {
		std::vector<double> &hzVec = hzPorEstacao[estacao];

		MemoResultados->Lines->Add("=== Estação " + estacao + " ===");
		MemoResultados->Lines->Add("  Séries: " + IntToStr((int)hzVec.size()));

		// =========================
		// Séries
		// =========================
		for (int i = 0; i < (int)hzVec.size(); i++) {
			int g; int m; long double s;
			DecimalParaGMS((long double)hzVec[i], g, m, s);

			MemoResultados->Lines->Add("  Série " + IntToStr(i+1) + ":");
			MemoResultados->Lines->Add(
				"    HZ (DEC): " + FormatFloat("0.000000000", hzVec[i])
			);
			MemoResultados->Lines->Add(
				"    HZ (GMS): " +
				IntToStr(g) + "° " + IntToStr(m) + "' " +
				FormatFloat("0.00", s) + "\""
			);
		}

		// =========================
		// Média e DP
		// =========================
		if (hzVec.size() >= 2) {

			double media = Media(hzVec);

			// converter HZ pra segundos
			std::vector<double> hzSegVec;
			for (double val : hzVec) {
				int g, m; long double s;
				DecimalParaGMS(val, g, m, s);

				double totalSeg = g * 3600.0 + m * 60.0 + s;
				hzSegVec.push_back(totalSeg);
			}

			// DP em segundos (CORRETO)
			double dpSeg = DesvioPadrao(hzSegVec);

			// arredondamento igual planilha
			dpSeg = round(dpSeg * 10.0) / 10.0;

			// média em GMS
			int gM, mM; long double sM;
			DecimalParaGMS(media, gM, mM, sM);

			// DP em GMS (SEM reconverter pra graus)
			int gD = 0;
			int mD = (int)(dpSeg / 60.0);
			long double sD = dpSeg - (mD * 60.0);

			MemoResultados->Lines->Add("  Média:");

			MemoResultados->Lines->Add(
				"    DEC: " +
				FormatFloat("0.000000000", media) +
				" ± " +
				FormatFloat("0.000000000", dpSeg / 3600.0)
			);

			MemoResultados->Lines->Add(
				"    GMS: " +
				IntToStr(gM) + "° " +
				IntToStr(mM) + "' " +
				FormatFloat("0.00", sM) + "\""
				" ± " +
				IntToStr(gD) + "° " +
				IntToStr(mD) + "' " +
				FormatFloat("0.0", sD) + "\""
			);

			somaMedias += media;
			totalAngulos++;
		} else {
			MemoResultados->Lines->Add("  (série única, sem média/DP)");
		}

		MemoResultados->Lines->Add("");
	}

	if (totalAngulos >= 2) {
		double erro = somaMedias - (totalAngulos - 2) * 180.0;
		double erroAbs = fabs(erro);

		int gE, mE;
		long double sE;
		DecimalParaGMS(erroAbs, gE, mE, sE);

		MemoResultados->Lines->Add("=== FECHAMENTO ANGULAR ===");
		MemoResultados->Lines->Add(
			"Erro (DEC): " + FormatFloat("0.0000000", erroAbs)
		);
		MemoResultados->Lines->Add(
			"Erro (GMS): " +
			IntToStr(gE) + "° " + IntToStr(mE) + "' " +
			FormatFloat("0.00", sE) + "\""
		);
	}

	PageControl1->ActivePageIndex = 1;
}
//---------------------------------------------------------------------------
void __fastcall TForm1::BitBtn5Click(TObject *Sender)
{
    if (SerieAtual >= 3) {
        ShowMessage("Número máximo de séries (3) atingido!");
        return;
    }

    // Descobre quais linhas pertencem à série atual
    // Coleta os pares de linhas da série atual
    std::vector<int> linhasDaSerieAtual;
    for (int r = 2; r < StringGrid1->RowCount; r += 2) {
        String s = StringGrid1->Cells[0][r].Trim();
        if (StrToIntDef(s, 0) == SerieAtual)
            linhasDaSerieAtual.push_back(r);
    }

    if (linhasDaSerieAtual.empty()) {
        ShowMessage("Adicione pelo menos uma estação na série atual antes de criar uma nova série!");
        return;
    }

    // Incrementa a série
    SerieAtual++;

    // Para cada par da série anterior, cria um par novo copiando Estação, Ré e Vante
    for (int i = 0; i < (int)linhasDaSerieAtual.size(); i++) {
        int linhaOrigem = linhasDaSerieAtual[i];

        int novaLinha = StringGrid1->RowCount;
        StringGrid1->RowCount = novaLinha + 2;

        // Limpa tudo
        for (int c = 0; c < StringGrid1->ColCount; c++) {
            StringGrid1->Cells[c][novaLinha]     = "";
            StringGrid1->Cells[c][novaLinha + 1] = "";
        }

        // Copia série, estação, ré e vante
        StringGrid1->Cells[0][novaLinha] = IntToStr(SerieAtual);
        StringGrid1->Cells[2][novaLinha]     = StringGrid1->Cells[2][linhaOrigem];     // Estação
        StringGrid1->Cells[2][novaLinha + 1] = StringGrid1->Cells[2][linhaOrigem + 1]; // Estação (2ª linha)
        StringGrid1->Cells[1][novaLinha]     = StringGrid1->Cells[1][linhaOrigem];     // Ré
        StringGrid1->Cells[5][novaLinha + 1] = StringGrid1->Cells[5][linhaOrigem + 1]; // Vante
	}

	// Rola para a primeira linha da nova série
	StringGrid1->Row = StringGrid1->RowCount - (linhasDaSerieAtual.size() * 2);
	StringGrid1->Invalidate();
}
//---------------------------------------------------------------------------
void __fastcall TForm1::BitBtn6Click(TObject *Sender)
{
    // Abre diálogo para salvar arquivo
	TSaveDialog *dlg = new TSaveDialog(this);
    dlg->Title   = "Exportar dados";
	dlg->Filter  = "Texto (*.txt)|*.txt|CSV (*.csv)|*.csv";
	dlg->DefaultExt = "csv";

	if (!dlg->Execute()) {
        delete dlg;
        return;
    }

    String nomeArquivo = dlg->FileName;
    delete dlg;

    std::unique_ptr<TStringList> linhas(new TStringList());

	// DADOS BRUTOS
	linhas->Add("=== DADOS BRUTOS ===");
    linhas->Add(
        "SERIE;PONTO_RE;ESTACAO;hi;hp;PONTO_VANTE;"
        "HZ_PD_GG;HZ_PD_MM;HZ_PD_SS;dH_PD;"
        "HZ_PI_GG;HZ_PI_MM;HZ_PI_SS;dH_PI"
    );

    for (int row = 2; row < StringGrid1->RowCount; row++)
    {
        String linha = "";
        for (int col = 0; col < StringGrid1->ColCount; col++)
        {
            linha += StringGrid1->Cells[col][row];
            if (col < StringGrid1->ColCount - 1)
                linha += ";";
        }
        linhas->Add(linha);
    }

    linhas->Add(""); // separação


	// RESULTADOS
    linhas->Add("=== RESULTADOS ===");
    linhas->Add("ESTACAO;SERIE;HZ_DEC;GG;MM;SS;TIPO");

    std::map<String, std::vector<double>> hzPorEstacao;
    std::vector<String> ordemEstacoes;

    double somaMedias = 0.0;
    int totalAngulos = 0;

    // --- cálculo ---
    for (int row = 2; row < StringGrid1->RowCount; row += 2)
    {
        if (row + 1 >= StringGrid1->RowCount) break;

        String estacao = StringGrid1->Cells[2][row].Trim();
        if (estacao.IsEmpty()) continue;

        double ggPD_re = StrToFloatDef(StringGrid1->Cells[6][row].Trim(), -1);
        double mmPD_re = StrToFloatDef(StringGrid1->Cells[7][row].Trim(), 0);
        double ssPD_re = StrToFloatDef(StringGrid1->Cells[8][row].Trim(), 0);

        double ggPI_re = StrToFloatDef(StringGrid1->Cells[10][row].Trim(), -1);
        double mmPI_re = StrToFloatDef(StringGrid1->Cells[11][row].Trim(), 0);
        double ssPI_re = StrToFloatDef(StringGrid1->Cells[12][row].Trim(), 0);

        double ggPD_va = StrToFloatDef(StringGrid1->Cells[6][row+1].Trim(), -1);
        double mmPD_va = StrToFloatDef(StringGrid1->Cells[7][row+1].Trim(), 0);
        double ssPD_va = StrToFloatDef(StringGrid1->Cells[8][row+1].Trim(), 0);

        double ggPI_va = StrToFloatDef(StringGrid1->Cells[10][row+1].Trim(), -1);
        double mmPI_va = StrToFloatDef(StringGrid1->Cells[11][row+1].Trim(), 0);
        double ssPI_va = StrToFloatDef(StringGrid1->Cells[12][row+1].Trim(), 0);

        if (ggPD_re < 0 || ggPI_re < 0 || ggPD_va < 0 || ggPI_va < 0)
            continue;

        double hz_re = (GMSparaDecimal(ggPD_re, mmPD_re, ssPD_re) +
                        (GMSparaDecimal(ggPI_re, mmPI_re, ssPI_re) - 180.0)) / 2.0;

        double hz_va = (GMSparaDecimal(ggPD_va, mmPD_va, ssPD_va) +
                        (GMSparaDecimal(ggPI_va, mmPI_va, ssPI_va) - 180.0)) / 2.0;

        double hz_est = hz_va - hz_re;
        if (hz_est < 0) hz_est += 360.0;
        if (hz_est >= 360) hz_est -= 360.0;

        if (hzPorEstacao.find(estacao) == hzPorEstacao.end())
            ordemEstacoes.push_back(estacao);

        hzPorEstacao[estacao].push_back(hz_est);
    }

    // --- exporta ---
    for (const String &estacao : ordemEstacoes)
    {
        std::vector<double> &hzVec = hzPorEstacao[estacao];

        for (int i = 0; i < (int)hzVec.size(); i++)
        {
			int g, m; long double s;
			DecimalParaGMS(hzVec[i], g, m, s);

            linhas->Add(
                estacao + ";" +
                IntToStr(i+1) + ";" +
                FormatFloat("0.0000000", hzVec[i]) + ";" +
                IntToStr(g) + ";" +
                IntToStr(m) + ";" +
                FormatFloat("0.000", s) + ";" +
                "SERIE"
            );
        }

        if (hzVec.size() >= 2)
        {
            double media = Media(hzVec);
            double dp = DesvioPadrao(hzVec);
            double dpSeg = dp * 3600.0;

			int gM, mM; long double sM;
			DecimalParaGMS(media, gM, mM, sM);

            // Média
            linhas->Add(
                estacao + ";-;" +
                FormatFloat("0.0000000", media) + ";" +
                IntToStr(gM) + ";" +
                IntToStr(mM) + ";" +
                FormatFloat("0.000", sM) + ";" +
                "MEDIA"
            );

            // DP (em segundos)
            linhas->Add(
                estacao + ";-;" +
                FormatFloat("0.0000000", dp) + ";" +
                "-;-;" +
                FormatFloat("0.0", dpSeg) + ";" +
                "DP_SEG"
            );

            somaMedias += media;
            totalAngulos++;
        }
    }

    linhas->Add("");

	// FECHAMENTO ANGULAR
    if (totalAngulos >= 2)
    {
        double erro = somaMedias - (totalAngulos - 2) * 180.0;
        double erroAbs = fabs(erro);

        int gE, mE; long double sE;
		DecimalParaGMS(erroAbs, gE, mE, sE);

        linhas->Add("=== FECHAMENTO ANGULAR ===");
        linhas->Add("TIPO;DEC;GG;MM;SS");

        linhas->Add(
            "ERRO;" +
            FormatFloat("0.0000000", erroAbs) + ";" +
            IntToStr(gE) + ";" +
            IntToStr(mE) + ";" +
            FormatFloat("0.00", sE)
        );
    }

	// SALVAR
    try {
        linhas->SaveToFile(nomeArquivo, TEncoding::UTF8);
        ShowMessage("Arquivo exportado com sucesso!\n" + nomeArquivo);
    }
    catch (const Exception &e) {
        ShowMessage("Erro ao salvar: " + e.Message);
    }
}
//---------------------------------------------------------------------------

void __fastcall TForm1::BitBtn7Click(TObject *Sender)
{
	// Abre diálogo para selecionar arquivo
	TOpenDialog *dlg = new TOpenDialog(this);
    dlg->Title  = "Importar dados";
	dlg->Filter = "Texto (*.txt)|*.txt|CSV (*.csv)|*.csv";

	if (!dlg->Execute()) {
		delete dlg;
		return;
    }

	String nomeArquivo = dlg->FileName;
	delete dlg;

	try {
		std::unique_ptr<TStringList> linhas(new TStringList());
		linhas->LoadFromFile(nomeArquivo, TEncoding::UTF8);

		// Limpa o grid atual
		for (int r = 2; r < StringGrid1->RowCount; r++)
			for (int c = 0; c < StringGrid1->ColCount; c++)
				StringGrid1->Cells[c][r] = "";

		SerieAtual = 1;
		StringGrid1->RowCount = 2; // só cabeçalho por enquanto

        std::unique_ptr<TStringList> colunas(new TStringList());
		colunas->Delimiter = ';';
		colunas->StrictDelimiter = true;

		bool lendoDados = false;
		int gridRow = 2;

		for (int i = 0; i < linhas->Count; i++)
        {
            String line = linhas->Strings[i].Trim();

            // Pula cabeçalho
            if (line.StartsWith("SERIE;")) {
                lendoDados = true;
                continue;
            }

            // Para quando chegar nos resultados
            if (line.StartsWith(";;;")) break;

            if (!lendoDados || line.IsEmpty()) continue;

            colunas->DelimitedText = line;

            // Garante que o grid tem linhas suficientes
            if (gridRow >= StringGrid1->RowCount)
                StringGrid1->RowCount = gridRow + 1;

            // Preenche cada coluna do grid
            for (int c = 0; c < StringGrid1->ColCount && c < colunas->Count; c++)
                StringGrid1->Cells[c][gridRow] = colunas->Strings[c];

            // Atualiza SerieAtual com o maior número de série encontrado
            int serie = StrToIntDef(colunas->Strings[0], 0);
            if (serie > SerieAtual)
                SerieAtual = serie;

            gridRow++;
        }

        // Garante número par de linhas de dados
        if ((StringGrid1->RowCount - 2) % 2 != 0)
            StringGrid1->RowCount++;

        StringGrid1->Invalidate();
        ShowMessage("Dados importados com sucesso!");
    }
    catch (const Exception &e) {
        ShowMessage("Erro ao importar: " + e.Message);
    }
}
//---------------------------------------------------------------------------

