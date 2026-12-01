using System.Windows;
using System.Windows.Controls;
using System.Windows.Input;
using System.Windows.Media;
using System.Windows.Media.Animation;

namespace LuaApiLauncher;

public partial class MenuActionButton : UserControl
{
    public static readonly DependencyProperty TextProperty = DependencyProperty.Register(
        nameof(Text), typeof(string), typeof(MenuActionButton),
        new PropertyMetadata("", (d, _) =>
        {
            var c = (MenuActionButton)d;
            var t = c.Text?.ToUpperInvariant() ?? "";
            c.Label.Text = t;
            c.LabelMeasure.Text = t;
        }));
    public static readonly DependencyProperty IsActionEnabledProperty = DependencyProperty.Register(
        nameof(IsActionEnabled), typeof(bool), typeof(MenuActionButton),
        new PropertyMetadata(true, (d, _) => ((MenuActionButton)d).ApplyState(true)));
    public static readonly DependencyProperty DisabledReasonProperty = DependencyProperty.Register(
        nameof(DisabledReason), typeof(string), typeof(MenuActionButton), new PropertyMetadata(""));
    /// <summary>
    /// Marks the one action the screen is for. A primary button gets a taller plate,
    /// a filled surface and a SemiBold label, so the menu shows a hierarchy instead
    /// of nine equally loud rows.
    /// </summary>
    public static readonly DependencyProperty IsPrimaryProperty = DependencyProperty.Register(
        nameof(IsPrimary), typeof(bool), typeof(MenuActionButton),
        new PropertyMetadata(false, (d, _) => ((MenuActionButton)d).ApplyPrimary()));

    public string Text { get => (string)GetValue(TextProperty); set => SetValue(TextProperty, value); }
    public bool IsActionEnabled { get => (bool)GetValue(IsActionEnabledProperty); set => SetValue(IsActionEnabledProperty, value); }
    public string DisabledReason { get => (string)GetValue(DisabledReasonProperty); set => SetValue(DisabledReasonProperty, value); }
    public bool IsPrimary { get => (bool)GetValue(IsPrimaryProperty); set => SetValue(IsPrimaryProperty, value); }
    public event EventHandler? Click;

    private bool _hover, _pressed, _focused;
    private readonly SolidColorBrush _fill = new(Theme.ButtonFill);
    private readonly SolidColorBrush _stroke = new(Theme.Stroke);

    public MenuActionButton()
    {
        InitializeComponent();
        Bg.Fill = _fill; Bg.Stroke = _stroke;
        RebuildGeometry();
        SizeChanged += (_, _) => RebuildGeometry();
        KeyDown += Root_KeyDown;
        KeyUp += Root_KeyUp;
        ApplyPrimary();
    }

    private void ApplyPrimary()
    {
        var primary = IsPrimary;
        Height = primary ? Theme.PrimaryButtonHeight : Theme.ButtonHeight;
        Label.FontSize = primary ? 15 : 13;
        LabelMeasure.FontSize = primary ? 15 : 13;
        RebuildGeometry();
        ApplyState(true);
    }

    private void RebuildGeometry()
    {
        var w = Width > 1 ? Width : Theme.ButtonWidth;
        var h = Height > 1 ? Height : Theme.ButtonHeight;
        var geo = Chamfer.Rect(w, h, Theme.ButtonChamfer);
        Bg.Data = geo;
        FocusBorder.Data = geo;
    }

    private void ApplyState(bool immediate = false)
    {
        var disabled = !IsActionEnabled;
        Cursor = disabled ? Cursors.Arrow : Cursors.Hand;
        ToolTip = disabled && !string.IsNullOrWhiteSpace(DisabledReason) ? DisabledReason : null;

        // States: disabled, primary (filled plate, dark label), selected/pressed (accent fill),
        // hover (lighter bg, white text, left bar), normal (unchanged).
        var darkText = Theme.WindowBg;
        Color fill, stroke, text, bottom;
        FontWeight weight = FontWeights.Normal;
        bool hoverBar = false;
        bool focusBorder = false;

        if (disabled)
        {
            fill = Theme.DisabledFill; stroke = Theme.DisabledStroke; text = Theme.DisabledText;
            bottom = Theme.DisabledStroke;
        }
        else if (IsPrimary)
        {
            // The primary action reads as a filled plate instead of an outlined row.
            // Same accent token as the pressed state, so no new colour enters the palette.
            fill = _pressed ? Theme.Pressed : _hover ? Theme.White : Theme.Accent;
            stroke = Theme.Accent; text = darkText; bottom = darkText;
            weight = FontWeights.SemiBold; hoverBar = _hover || _pressed;
        }
        else if (_pressed)
        {
            // Selected/active: light fill (as now), dark text/underline, SemiBold. Contrast >= 7:1.
            fill = Theme.Accent; stroke = Theme.Accent; text = darkText;
            bottom = darkText; weight = FontWeights.SemiBold;
        }
        else if (_hover)
        {
            // Hover (not selected): slightly lighter than normal, white text, left accent bar 3px.
            fill = Color.FromArgb(0xE0, 0x2A, 0x30, 0x3D);
            stroke = _focused ? Theme.White : Color.FromArgb(0xFF, 0x4A, 0x52, 0x64);
            text = Theme.White; bottom = Theme.Accent;
            hoverBar = true; focusBorder = _focused;
        }
        else
        {
            // Normal: unchanged.
            fill = Theme.ButtonFill; stroke = Theme.Stroke; text = Theme.TextPrimary;
            bottom = Theme.Accent; focusBorder = _focused;
        }

        var dur = immediate ? TimeSpan.Zero : TimeSpan.FromMilliseconds(Theme.HoverMs);
        Anim(_fill, fill, dur);
        Anim(_stroke, stroke, dur);
        Label.Foreground = Theme.B(text);
        Label.FontWeight = weight;
        BottomLine.Fill = Theme.B(bottom);

        HoverBar.Visibility = hoverBar ? Visibility.Visible : Visibility.Collapsed;
        HoverBar.Fill = IsPrimary ? Theme.B(darkText) : Theme.AccentB;
        FocusBorder.Visibility = focusBorder ? Visibility.Visible : Visibility.Collapsed;
        FocusBorder.Stroke = Theme.WhiteB;
    }

    private static void Anim(SolidColorBrush b, Color to, TimeSpan dur)
    {
        b.BeginAnimation(SolidColorBrush.ColorProperty, null);
        if (dur == TimeSpan.Zero) b.Color = to;
        else b.BeginAnimation(SolidColorBrush.ColorProperty, new ColorAnimation(to, dur) { EasingFunction = new QuadraticEase { EasingMode = EasingMode.EaseOut } });
    }

    private void Root_MouseEnter(object sender, MouseEventArgs e) { _hover = true; if (IsActionEnabled) { ApplyState(); UiSfx.PlayHover(); } }
    private void Root_MouseLeave(object sender, MouseEventArgs e) { _hover = false; _pressed = false; ApplyState(); }
    private void Root_MouseDown(object sender, MouseButtonEventArgs e) { if (!IsActionEnabled) return; _pressed = true; Focus(); ApplyState(true); }
    private void Root_MouseUp(object sender, MouseButtonEventArgs e)
    {
        if (!IsActionEnabled) return;
        var was = _pressed; _pressed = false; ApplyState();
        if (was && IsMouseOver) { UiSfx.PlayClick(); Click?.Invoke(this, EventArgs.Empty); }
    }

    private void PerformClick()
    {
        if (!IsActionEnabled) return;
        UiSfx.PlayClick();
        Click?.Invoke(this, EventArgs.Empty);
    }

    private void Root_KeyDown(object sender, KeyEventArgs e)
    {
        if (!IsActionEnabled) return;
        if (e.Key == Key.Enter)
        {
            PerformClick();
            e.Handled = true;
        }
        else if (e.Key == Key.Space)
        {
            _pressed = true;
            ApplyState(true);
            e.Handled = true;
        }
    }

    private void Root_KeyUp(object sender, KeyEventArgs e)
    {
        if (!IsActionEnabled) return;
        if (e.Key == Key.Space)
        {
            var was = _pressed;
            _pressed = false;
            ApplyState(true);
            if (was) PerformClick();
            e.Handled = true;
        }
    }

    private void Root_GotFocus(object sender, RoutedEventArgs e) { _focused = true; ApplyState(true); }
    private void Root_LostFocus(object sender, RoutedEventArgs e) { _focused = false; _pressed = false; ApplyState(true); }
}
