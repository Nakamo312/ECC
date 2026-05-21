from pathlib import Path
from zipfile import ZIP_DEFLATED, ZipFile

from docx import Document
from docx.enum.section import WD_SECTION_START
from docx.enum.style import WD_STYLE_TYPE
from docx.enum.table import WD_TABLE_ALIGNMENT, WD_CELL_VERTICAL_ALIGNMENT
from docx.enum.text import WD_ALIGN_PARAGRAPH
from docx.oxml import OxmlElement
from docx.oxml.ns import qn
from docx.shared import Cm, Pt


ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "report" / "ecc_report.docx"


def set_cell_text(cell, text, bold=False):
    paragraph = cell.paragraphs[0]
    paragraph.alignment = WD_ALIGN_PARAGRAPH.CENTER
    run = paragraph.add_run(text)
    run.bold = bold
    run.font.name = "Times New Roman"
    run.font.size = Pt(14)
    run._element.rPr.rFonts.set(qn("w:eastAsia"), "Times New Roman")


def clear_cell_borders(cell):
    tc_pr = cell._tc.get_or_add_tcPr()
    borders = tc_pr.first_child_found_in("w:tcBorders")
    if borders is None:
        borders = OxmlElement("w:tcBorders")
        tc_pr.append(borders)
    for edge in ("top", "left", "bottom", "right", "insideH", "insideV"):
        tag = "w:{}".format(edge)
        element = borders.find(qn(tag))
        if element is None:
            element = OxmlElement(tag)
            borders.append(element)
        element.set(qn("w:val"), "nil")


def add_field(paragraph, instruction):
    run = paragraph.add_run()
    fld_char = OxmlElement("w:fldChar")
    fld_char.set(qn("w:fldCharType"), "begin")
    run._r.append(fld_char)

    run = paragraph.add_run()
    instr = OxmlElement("w:instrText")
    instr.set(qn("xml:space"), "preserve")
    instr.text = instruction
    run._r.append(instr)

    run = paragraph.add_run()
    fld_char = OxmlElement("w:fldChar")
    fld_char.set(qn("w:fldCharType"), "separate")
    run._r.append(fld_char)

    paragraph.add_run("Обновите поле в Word: выделить оглавление, F9.")

    run = paragraph.add_run()
    fld_char = OxmlElement("w:fldChar")
    fld_char.set(qn("w:fldCharType"), "end")
    run._r.append(fld_char)


def math_run(text):
    run = OxmlElement("m:r")
    run_pr = OxmlElement("m:rPr")
    run.append(run_pr)
    text_el = OxmlElement("m:t")
    text_el.text = text
    run.append(text_el)
    return run


def math_arg(tag, children):
    arg = OxmlElement(tag)
    for child in children:
        arg.append(child)
    return arg


def math_sup(base_children, sup_children):
    element = OxmlElement("m:sSup")
    element.append(OxmlElement("m:sSupPr"))
    element.append(math_arg("m:e", base_children))
    element.append(math_arg("m:sup", sup_children))
    return element


def math_sub(base_children, sub_children):
    element = OxmlElement("m:sSub")
    element.append(OxmlElement("m:sSubPr"))
    element.append(math_arg("m:e", base_children))
    element.append(math_arg("m:sub", sub_children))
    return element


def math_subsup(base_children, sub_children, sup_children):
    element = OxmlElement("m:sSubSup")
    element.append(OxmlElement("m:sSubSupPr"))
    element.append(math_arg("m:e", base_children))
    element.append(math_arg("m:sub", sub_children))
    element.append(math_arg("m:sup", sup_children))
    return element


def math_frac(num_children, den_children):
    element = OxmlElement("m:f")
    element.append(OxmlElement("m:fPr"))
    element.append(math_arg("m:num", num_children))
    element.append(math_arg("m:den", den_children))
    return element


def omath_para(children):
    para = OxmlElement("m:oMathPara")
    para_pr = OxmlElement("m:oMathParaPr")
    jc = OxmlElement("m:jc")
    jc.set(qn("m:val"), "center")
    para_pr.append(jc)
    para.append(para_pr)

    math = OxmlElement("m:oMath")
    for child in children:
        math.append(child)
    para.append(math)
    return para


def curve_equation_omml():
    return omath_para([
        math_run("E("),
        math_sub([math_run("F")], [math_run("p")]),
        math_run("): "),
        math_sup([math_run("y")], [math_run("2")]),
        math_run(" = "),
        math_sup([math_run("x")], [math_run("3")]),
        math_run(" + ax + b mod p"),
    ])


def nonsingular_equation_omml():
    return omath_para([
        math_run("4"),
        math_sup([math_run("a")], [math_run("3")]),
        math_run(" + 27"),
        math_sup([math_run("b")], [math_run("2")]),
        math_run(" != 0 mod p"),
    ])


def field_mod_equation_omml():
    return omath_para([
        math_run("r = x mod p, 0 <= r < p"),
    ])


def field_inv_equation_omml():
    return omath_para([
        math_run("x"),
        math_run(" * "),
        math_sup([math_run("x")], [math_run("-1")]),
        math_run(" = 1 mod p"),
    ])


def jacobian_equation_omml():
    return omath_para([
        math_run("P = (X:Y:Z), "),
        math_run("x = "),
        math_frac([math_run("X")], [math_sup([math_run("Z")], [math_run("2")])]),
        math_run(", y = "),
        math_frac([math_run("Y")], [math_sup([math_run("Z")], [math_run("3")])]),
    ])


def inverse_point_equation_omml():
    return omath_para([
        math_run("-P = (X : -Y : Z)"),
    ])


def doubling_equation_omml():
    return omath_para([
        math_run("M = 3"),
        math_sup([math_run("X")], [math_run("2")]),
        math_run(" + a"),
        math_sup([math_run("Z")], [math_run("4")]),
        math_run(", "),
        math_sub([math_run("X")], [math_run("3")]),
        math_run(" = "),
        math_sup([math_run("M")], [math_run("2")]),
        math_run(" - 2S"),
    ])


def addition_equation_omml():
    return omath_para([
        math_run("H = "),
        math_sub([math_run("U")], [math_run("2")]),
        math_run(" - "),
        math_sub([math_run("U")], [math_run("1")]),
        math_run(", R = "),
        math_sub([math_run("S")], [math_run("2")]),
        math_run(" - "),
        math_sub([math_run("S")], [math_run("1")]),
    ])


def add_math_block(document, omml, number):
    table = document.add_table(rows=1, cols=2)
    table.alignment = WD_TABLE_ALIGNMENT.CENTER
    table.autofit = False
    table.columns[0].width = Cm(14.5)
    table.columns[1].width = Cm(2.0)

    formula_cell = table.cell(0, 0)
    number_cell = table.cell(0, 1)
    formula_cell.vertical_alignment = WD_CELL_VERTICAL_ALIGNMENT.CENTER
    number_cell.vertical_alignment = WD_CELL_VERTICAL_ALIGNMENT.CENTER
    clear_cell_borders(formula_cell)
    clear_cell_borders(number_cell)

    paragraph = formula_cell.paragraphs[0]
    paragraph.alignment = WD_ALIGN_PARAGRAPH.CENTER
    paragraph._p.append(omml)

    set_cell_text(number_cell, f"({number})")

    spacer = document.add_paragraph()
    spacer.paragraph_format.space_after = Pt(0)


def set_update_fields(path):
    tmp = path.with_suffix(".tmp.docx")
    with ZipFile(path, "r") as src, ZipFile(tmp, "w", ZIP_DEFLATED) as dst:
        for item in src.infolist():
            data = src.read(item.filename)
            if item.filename == "word/settings.xml":
                settings = data.decode("utf-8")
                if "w:updateFields" not in settings:
                    settings = settings.replace(
                        "</w:settings>",
                        '<w:updateFields w:val="true"/></w:settings>',
                    )
                    data = settings.encode("utf-8")
            dst.writestr(item, data)
    tmp.replace(path)


def configure_styles(document):
    styles = document.styles

    normal = styles["Normal"]
    normal.font.name = "Times New Roman"
    normal.font.size = Pt(14)
    normal._element.rPr.rFonts.set(qn("w:eastAsia"), "Times New Roman")
    normal.paragraph_format.line_spacing = 1.5
    normal.paragraph_format.space_after = Pt(6)
    normal.paragraph_format.first_line_indent = Cm(1.25)

    for name, size in (("Heading 1", 16), ("Heading 2", 15), ("Heading 3", 14)):
        style = styles[name]
        style.font.name = "Times New Roman"
        style.font.size = Pt(size)
        style.font.bold = True
        style._element.rPr.rFonts.set(qn("w:eastAsia"), "Times New Roman")
        style.paragraph_format.line_spacing = 1.5
        style.paragraph_format.space_before = Pt(12)
        style.paragraph_format.space_after = Pt(6)
        style.paragraph_format.first_line_indent = None

    if "Code Listing" not in styles:
        code = styles.add_style("Code Listing", WD_STYLE_TYPE.PARAGRAPH)
    else:
        code = styles["Code Listing"]
    code.font.name = "Courier New"
    code.font.size = Pt(9)
    code._element.rPr.rFonts.set(qn("w:eastAsia"), "Courier New")
    code.paragraph_format.line_spacing = 1.0
    code.paragraph_format.space_after = Pt(0)
    code.paragraph_format.first_line_indent = None


def add_body_paragraph(document, text):
    paragraph = document.add_paragraph(text)
    paragraph.style = document.styles["Normal"]
    paragraph.alignment = WD_ALIGN_PARAGRAPH.JUSTIFY
    return paragraph


def add_code_listing(document, caption, code):
    paragraph = document.add_paragraph()
    paragraph.style = document.styles["Normal"]
    paragraph.paragraph_format.first_line_indent = None
    paragraph.alignment = WD_ALIGN_PARAGRAPH.CENTER
    run = paragraph.add_run(caption)
    run.bold = True
    run.font.name = "Times New Roman"
    run.font.size = Pt(14)
    run._element.rPr.rFonts.set(qn("w:eastAsia"), "Times New Roman")

    for line in code.strip("\n").splitlines():
        p = document.add_paragraph(style="Code Listing")
        r = p.add_run(line)
        r.font.name = "Courier New"
        r.font.size = Pt(9)
        r._element.rPr.rFonts.set(qn("w:eastAsia"), "Courier New")


def build():
    document = Document()
    configure_styles(document)

    section = document.sections[0]
    section.top_margin = Cm(2)
    section.bottom_margin = Cm(2)
    section.left_margin = Cm(3)
    section.right_margin = Cm(1.5)

    title = document.add_paragraph()
    title.alignment = WD_ALIGN_PARAGRAPH.CENTER
    title.paragraph_format.space_after = Pt(18)
    run = title.add_run("Арифметика эллиптических кривых над конечными полями")
    run.bold = True
    run.font.name = "Times New Roman"
    run.font.size = Pt(16)
    run._element.rPr.rFonts.set(qn("w:eastAsia"), "Times New Roman")

    subtitle = document.add_paragraph()
    subtitle.alignment = WD_ALIGN_PARAGRAPH.CENTER
    subtitle.paragraph_format.space_after = Pt(24)
    run = subtitle.add_run("Отчёт по лабораторной работе")
    run.font.name = "Times New Roman"
    run.font.size = Pt(14)
    run._element.rPr.rFonts.set(qn("w:eastAsia"), "Times New Roman")

    document.add_heading("Оглавление", level=1)
    toc = document.add_paragraph()
    add_field(toc, r'TOC \o "1-3" \h \z \u')

    document.add_section(WD_SECTION_START.NEW_PAGE)

    document.add_heading("1. Постановка задачи и область реализации", level=1)

    add_body_paragraph(
        document,
        "Цель работы состоит в реализации библиотеки для выполнения операций в группе "
        "точек эллиптической кривой над конечным полем простого порядка. В работе "
        "рассматривается короткая форма Вейерштрасса, где вычисления выполняются по "
        "модулю простого числа p. Такой выбор соответствует требованиям задания и "
        "позволяет отделить арифметику поля от групповых операций над точками."
    )

    add_math_block(document, curve_equation_omml(), 1)

    add_body_paragraph(
        document,
        "Реализованная библиотека поддерживает создание кривой, проверку принадлежности "
        "точки кривой, построение точки по координатам, получение нейтрального элемента, "
        "сложение точек, нахождение обратной точки и два варианта умножения точки на "
        "целое число. Отдельно реализованы порождение точки на заданной кривой и подсчёт "
        "количества точек кривой методом Шенкса-Местре."
    )

    document.add_heading("1.1. Условия корректности кривой", level=2)

    add_body_paragraph(
        document,
        "При создании объекта кривой проверяется, что модуль p является простым числом "
        "и больше трёх. Коэффициенты a и b приводятся по модулю p. Затем выполняется "
        "проверка невырожденности: дискриминант не должен обращаться в нуль. Без этого "
        "условия множество точек не образует корректную группу, поэтому дальнейшие "
        "операции над такой кривой запрещаются."
    )

    add_math_block(document, nonsingular_equation_omml(), 2)

    document.add_heading("1.2. Состав реализованных возможностей", level=2)

    add_body_paragraph(
        document,
        "Базовые операции над точками выполнены на уровне расширения языка Python, "
        "написанного на C с использованием библиотеки GMP для длинной арифметики. "
        "Внешний интерфейс оставлен простым: кривая создаётся как объект Curve, точка "
        "как объект Point, сложение записывается оператором сложения, обратная точка "
        "оператором унарного минуса, а умножение на число — оператором умножения или "
        "явными методами для двоичного и троичного способов."
    )

    add_body_paragraph(
        document,
        "Внутреннее представление точек переведено в якобианские координаты. Это "
        "позволяет выполнять последовательные сложения и удвоения без обращения "
        "элемента поля на каждом шаге. Обратное преобразование в аффинные координаты "
        "выполняется только при чтении координат точки, выводе объекта и сравнении "
        "результатов."
    )

    document.add_heading("1.3. Границы текущего отчёта", level=2)

    add_body_paragraph(
        document,
        "В следующих разделах отчёта будут последовательно описаны арифметика конечного "
        "поля, сложение и удвоение точек в якобианских координатах, два алгоритма "
        "умножения точки на число, построение точки через извлечение квадратного корня "
        "по модулю простого числа, а также подсчёт порядка кривой методом "
        "Шенкса-Местре. Для основных методов будут приведены листинги фрагментов кода, "
        "в которых непосредственно реализована математическая часть."
    )

    document.add_heading("2. Арифметика конечного поля", level=1)

    add_body_paragraph(
        document,
        "Все вычисления выполняются в поле вычетов по простому модулю p. Поэтому каждая "
        "промежуточная величина после сложения, вычитания, умножения или возведения в "
        "степень приводится к каноническому представителю от нуля до p - 1. Такой "
        "порядок важен не только для корректности сравнения точек, но и для устойчивой "
        "работы алгоритмов извлечения корня и обращения элемента поля."
    )

    add_math_block(document, field_mod_equation_omml(), 3)

    document.add_heading("2.1. Приведение по модулю", level=2)

    add_body_paragraph(
        document,
        "Приведение реализовано отдельной функцией, чтобы остальные части библиотеки не "
        "дублировали обработку отрицательных значений. После вызова функции GMP для "
        "остатка выполняется дополнительная проверка знака. Если результат оказался "
        "отрицательным, к нему прибавляется модуль p. В итоге все дальнейшие операции "
        "работают с единым представлением элементов поля."
    )

    add_code_listing(
        document,
        "Листинг 1 — приведение элемента поля к каноническому виду",
        """
void ecc_field_mod(mpz_t r, const mpz_t x, const mpz_t p) {
    mpz_mod(r, x, p);

    if (mpz_sgn(r) < 0) {
        mpz_add(r, r, p);
    }
}
        """,
    )

    document.add_heading("2.2. Обращение элемента", level=2)

    add_body_paragraph(
        document,
        "Обратный элемент используется при переходе из якобианских координат в "
        "аффинные, а также в алгоритмах конечного поля. В основной цепочке сложений и "
        "удвоений точек обращение специально исключено, поскольку эта операция заметно "
        "дороже сложения и умножения по модулю. Само обращение выполняется функцией GMP, "
        "после чего результат также приводится к каноническому виду."
    )

    add_math_block(document, field_inv_equation_omml(), 4)

    add_code_listing(
        document,
        "Листинг 2 — нахождение обратного элемента поля",
        """
int ecc_field_inv(mpz_t r, const mpz_t x, const mpz_t p) {
    mpz_t x_mod;
    mpz_init(x_mod);

    ecc_field_mod(x_mod, x, p);

    int ok = mpz_invert(r, x_mod, p) != 0;

    if (ok) {
        ecc_field_mod(r, r, p);
    }

    mpz_clear(x_mod);

    return ok;
}
        """,
    )

    document.add_heading("2.3. Проверка простоты и символ Лежандра", level=2)

    add_body_paragraph(
        document,
        "При создании кривой модуль проверяется как вероятно простой. Это соответствует "
        "постановке задачи, где группа точек строится именно над полем, а не над кольцом "
        "вычетов по составному модулю. Для поиска точки на кривой дополнительно "
        "используется символ Лежандра: он показывает, является ли правая часть уравнения "
        "квадратичным вычетом. Если значение равно единице, можно извлекать квадратный "
        "корень по модулю p; если значение равно минус единице, выбранная координата x "
        "не задаёт точку кривой."
    )

    add_code_listing(
        document,
        "Листинг 3 — вычисление символа Лежандра",
        """
int ecc_field_legendre(const mpz_t a, const mpz_t p) {
    mpz_t x, exp, res;
    mpz_inits(x, exp, res, NULL);

    ecc_field_mod(x, a, p);

    if (mpz_sgn(x) == 0) {
        mpz_clears(x, exp, res, NULL);
        return 0;
    }

    mpz_sub_ui(exp, p, 1);
    mpz_fdiv_q_2exp(exp, exp, 1);
    mpz_powm(res, x, exp, p);

    int value = mpz_cmp_ui(res, 1) == 0 ? 1 : -1;

    mpz_clears(x, exp, res, NULL);
    return value;
}
        """,
    )

    document.save(OUT)
    set_update_fields(OUT)


if __name__ == "__main__":
    build()
