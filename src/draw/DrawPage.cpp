#include "draw/DrawPage.h"

#include "draw/DrawCanvas.h"
#include "draw/ToolIcons.h"

#include <QAction>
#include <QActionGroup>
#include <QKeyEvent>
#include <QMenu>
#include <QTimer>
#include <QToolBar>
#include <QToolButton>
#include <QVBoxLayout>

using Tool = DrawCanvas::Tool;

namespace {

// Couleurs d'Excalidraw.
const QColor StrokeColors[] = {{0x1e, 0x1e, 0x1e}, {0xe0, 0x31, 0x31}, {0x2f, 0x9e, 0x44},
                               {0x19, 0x71, 0xc2}, {0xf0, 0x8c, 0x00}};
const QColor FillColors[] = {{}, {0xff, 0xc9, 0xc9}, {0xb2, 0xf2, 0xbb}, {0xa5, 0xd8, 0xff}, {0xff, 0xec, 0x99}};
const char *const ColorNames[] = {"noir", "rouge", "vert", "bleu", "orange"};
const char *const FillNames[] = {"aucun", "rouge", "vert", "bleu", "jaune"};

} // namespace

DrawPage::DrawPage(QWidget *parent)
    : QWidget(parent)
    , m_canvas(new DrawCanvas(this))
    , m_bar(new QToolBar(this))
    , m_menu(new QMenu(this))
    , m_tools(new QActionGroup(this))
{
    // Posée sur l'éditeur de texte de l'onglet : rien ne doit lui parvenir.
    setAttribute(Qt::WA_NoMousePropagation);
    setContextMenuPolicy(Qt::PreventContextMenu);
    setAutoFillBackground(true);
    setFocusProxy(m_canvas);
    buildMenu();
    buildToolBar();
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(m_bar);
    layout->addWidget(m_canvas, 1);
    connect(m_canvas, &DrawCanvas::toolChanged, this, &DrawPage::syncTool);
    syncTool();
    applyColors();
}

void DrawPage::buildMenu()
{
    // Touches montrées seulement : elles arrivent par keyPressEvent ou runCommand.
    const auto add = [&](const QString &text, const QKeySequence &key, void (DrawCanvas::*command)()) {
        QAction *action = m_menu->addAction(text);
        action->setShortcut(key);
        action->setShortcutContext(Qt::WidgetShortcut);
        connect(action, &QAction::triggered, m_canvas, command);
    };
    add(tr("Dupliquer"), QKeySequence(QStringLiteral("Ctrl+D")), &DrawCanvas::duplicateSelection);
    add(tr("Supprimer"), QKeySequence(Qt::Key_Delete), &DrawCanvas::deleteSelection);
    m_menu->addSeparator();
    add(tr("Taille réelle"), QKeySequence(QStringLiteral("Ctrl+0")), &DrawCanvas::resetZoom);
    add(tr("Tout voir"), QKeySequence(QStringLiteral("Ctrl+1")), &DrawCanvas::showAll);
}

void DrawPage::buildToolBar()
{
    m_bar->setIconSize({24, 24});

    auto *button = new QToolButton(m_bar);
    button->setMenu(m_menu);
    button->setPopupMode(QToolButton::InstantPopup);
    button->setToolTip(tr("Dessin"));
    button->setFocusPolicy(Qt::NoFocus);
    m_bar->addWidget(button);
    m_iconUpdates << [button](const QColor &ink) { button->setIcon(ToolIcons::menu(ink)); };
    // « Suite » d'une barre trop étroite : sans icône visible sur fond sombre.
    if (auto *more = m_bar->findChild<QToolButton *>(QStringLiteral("qt_toolbar_ext_button")))
        m_iconUpdates << [more](const QColor &ink) { more->setIcon(ToolIcons::more(ink)); };
    m_bar->addSeparator();

    const struct { Tool tool; QString name; Qt::Key key; } tools[] = {
        {Tool::Select, tr("Sélection"), Qt::Key_V}, {Tool::Rectangle, tr("Rectangle"), Qt::Key_R},
        {Tool::Ellipse, tr("Ellipse"), Qt::Key_E},  {Tool::Arrow, tr("Flèche"), Qt::Key_A},
        {Tool::Line, tr("Ligne"), Qt::Key_L},       {Tool::Pencil, tr("Crayon"), Qt::Key_P},
        {Tool::Text, tr("Texte"), Qt::Key_T}};
    for (const auto &t : tools) {
        QAction *action = m_bar->addAction(t.name);
        action->setCheckable(true);
        action->setToolTip(QStringLiteral("%1 (%2)").arg(t.name, QKeySequence(t.key).toString()));
        action->setData(int(t.tool));
        m_tools->addAction(action);
        connect(action, &QAction::triggered, this, [this, tool = t.tool] { m_canvas->setTool(tool); });
        m_iconUpdates << [action, tool = t.tool](const QColor &ink) { action->setIcon(ToolIcons::tool(tool, ink)); };
    }

    // Groupe de choix exclusifs : le premier coché est celui du style de départ.
    const auto choice = [&](QActionGroup *group, const QString &tip, bool checked, auto apply, auto icon) {
        QAction *action = m_bar->addAction(tip);
        action->setToolTip(tip);
        action->setCheckable(true);
        action->setChecked(checked);
        group->addAction(action);
        connect(action, &QAction::triggered, this, apply);
        m_iconUpdates << [action, icon](const QColor &ink) { action->setIcon(icon(ink)); };
    };
    m_bar->addSeparator();
    auto *strokes = new QActionGroup(this);
    for (int i = 0; i < 5; ++i) {
        const QColor color = StrokeColors[i];
        choice(strokes, tr("Trait %1").arg(QString::fromUtf8(ColorNames[i])), i == 0,
               [this, color] { m_canvas->setStroke(color); },
               [i, color](const QColor &ink) { return ToolIcons::stroke(i == 0 ? ink : color); });
    }
    m_bar->addSeparator();
    auto *fills = new QActionGroup(this);
    for (int i = 0; i < 5; ++i) {
        const QColor color = FillColors[i];
        choice(fills, tr("Fond %1").arg(QString::fromUtf8(FillNames[i])), i == 0,
               [this, color] { m_canvas->setFill(color); },
               [color](const QColor &ink) { return ToolIcons::fill(color, ink); });
    }
    QAction *hachure = m_bar->addAction(tr("Fond hachuré"));
    hachure->setCheckable(true);
    connect(hachure, &QAction::triggered, this, [this](bool on) {
        m_canvas->setFillStyle(on ? QStringLiteral("hachure") : QStringLiteral("solid"));
    });
    m_iconUpdates << [hachure](const QColor &ink) { hachure->setIcon(ToolIcons::hachure(ink)); };
    m_bar->addSeparator();
    auto *widths = new QActionGroup(this);
    const QString widthNames[] = {tr("Trait fin"), tr("Trait moyen"), tr("Trait épais")};
    for (int i = 0; i < 3; ++i) {
        const double width = 1 << i;
        choice(widths, widthNames[i], i == 1, [this, width] { m_canvas->setStrokeWidth(width); },
               [width](const QColor &ink) { return ToolIcons::width(width, ink); });
    }
    m_bar->addSeparator();
    QAction *sheet = m_bar->addAction(tr("Feuille claire ou sombre"));
    connect(sheet, &QAction::triggered, this, [this] {
        m_flipped = !m_flipped;
        applyColors();
    });
    m_iconUpdates << [sheet](const QColor &ink) { sheet->setIcon(ToolIcons::paper(ink)); };
}

void DrawPage::setTheme(const Theme &theme)
{
    m_theme = theme;
    applyColors();
}

void DrawPage::applyColors()
{
    const bool dark = m_theme.isDark != m_flipped;
    m_canvas->setPaper(dark, !m_flipped ? m_theme.background : dark ? QColor(0x1b, 0x1f, 0x2a) : QColor(Qt::white));
    // Couleur du thème et non de la palette, qui change après la création du cahier.
    // Barre à plat ; le choix actif est teinté, son icône reste lisible.
    m_bar->setStyleSheet(QStringLiteral(
        "QToolBar { border: none; spacing: 1px; padding: 3px; background: %1; }"
        "QToolBar::separator { width: 1px; margin: 5px 6px; background: rgba(128, 140, 165, 90); }"
        "QToolButton { border: none; border-radius: 6px; padding: 3px; background: transparent; }"
        "QToolButton:hover { background: rgba(128, 140, 165, 50); }"
        "QToolButton:checked { background: rgba(59, 125, 221, 85); }"
        "QToolButton::menu-indicator { image: none; }")
                             .arg(m_theme.windowBackground.name()));
    for (const auto &update : std::as_const(m_iconUpdates))
        update(m_theme.foreground);
}

void DrawPage::syncTool()
{
    for (QAction *action : m_tools->actions()) {
        if (action->data().toInt() == int(m_canvas->tool()))
            action->setChecked(true);
    }
}

bool DrawPage::runCommand(const QString &id)
{
    static const QHash<QString, void (DrawCanvas::*)()> commands = {
        {QStringLiteral("core:undo"), &DrawCanvas::undo},
        {QStringLiteral("core:redo"), &DrawCanvas::redo},
        {QStringLiteral("core:cut"), &DrawCanvas::cutSelection},
        {QStringLiteral("core:copy"), &DrawCanvas::copySelection},
        {QStringLiteral("core:paste"), &DrawCanvas::paste},
        {QStringLiteral("core:select-all"), &DrawCanvas::selectAll},
        {QStringLiteral("editor:duplicate-lines"), &DrawCanvas::duplicateSelection},
        // ctrl-d, comme dans Excalidraw.
        {QStringLiteral("find-and-replace:select-next"), &DrawCanvas::duplicateSelection},
        {QStringLiteral("editor:consolidate-selections"), &DrawCanvas::escape},
    };
    const auto command = commands.value(id);
    if (!command)
        return false;
    // Texte en cours de saisie : il a ses propres touches ; seul Échap le termine.
    if (!m_canvas->isEditingText() || id == QLatin1String("editor:consolidate-selections"))
        (m_canvas->*command)();
    return true;
}

void DrawPage::keyPressEvent(QKeyEvent *event)
{
    // Touches que la feuille n'a pas prises. Toujours acceptées : sinon elles iraient taper
    // dans le texte caché dessous.
    const Qt::KeyboardModifiers mods = event->modifiers() & ~Qt::KeypadModifier;
    event->accept();
    if (m_canvas->isEditingText())
        return;
    if (mods == Qt::ControlModifier && event->key() == Qt::Key_0) {
        m_canvas->resetZoom();
    } else if (mods == Qt::ControlModifier && event->key() == Qt::Key_1) {
        m_canvas->showAll();
    } else if (mods == Qt::NoModifier) {
        switch (event->key()) {
        case Qt::Key_V: m_canvas->setTool(Tool::Select); break;
        case Qt::Key_R: m_canvas->setTool(Tool::Rectangle); break;
        case Qt::Key_E: m_canvas->setTool(Tool::Ellipse); break;
        case Qt::Key_A: m_canvas->setTool(Tool::Arrow); break;
        case Qt::Key_L: m_canvas->setTool(Tool::Line); break;
        case Qt::Key_P: m_canvas->setTool(Tool::Pencil); break;
        case Qt::Key_T: m_canvas->setTool(Tool::Text); break;
        case Qt::Key_Delete:
        case Qt::Key_Backspace: m_canvas->deleteSelection(); break;
        default: break;
        }
    }
}

void DrawPage::fitWhenShown()
{
    m_fitPending = true;
    if (isVisible())
        showEvent(nullptr);
}

void DrawPage::showEvent(QShowEvent *event)
{
    if (event)
        QWidget::showEvent(event);
    if (!std::exchange(m_fitPending, false))
        return;
    // Après la mise en page, quand la feuille a sa taille.
    QTimer::singleShot(0, this, [this] {
        if (!m_canvas->scene().elements().isEmpty())
            m_canvas->showAll();
    });
}
