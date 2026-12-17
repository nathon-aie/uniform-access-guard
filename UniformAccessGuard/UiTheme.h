#pragma once

// Shared runtime styling for all three forms ("Premium black + gold" design system).
// Layout, colours and fonts live in each form's InitializeComponent (Designer-editable);
// this class adds what the Designer cannot express — rounded corners everywhere:
//   - Panels tagged "card" / "soft" / "dark" / "pill" paint a rounded surface (ForeColor = fill for soft/pill)
//   - Buttons are painted with radius-10 corners and hover / pressed / disabled / keyboard-focus states
//   - PictureBoxes, filled Labels and plain colour Panels get anti-aliased rounded corners
// Usage: UiTheme::Attach(this); right after InitializeComponent().

namespace UniformAccessGuard {

	ref class UiTheme abstract sealed {
	public:
		static System::Drawing::Color Card() { return System::Drawing::Color::White; }
		static System::Drawing::Color Dark() { return System::Drawing::Color::FromArgb(28, 25, 23); }
		static System::Drawing::Color Gold() { return System::Drawing::Color::FromArgb(161, 98, 7); }

		static void RefreshButton(System::Windows::Forms::Button^ b) {
			if (b == nullptr) return;
			s_rest[b] = gcnew array<System::Drawing::Color>{ b->BackColor, b->FlatAppearance->BorderColor };
			b->Invalidate();
		}

		static void Attach(System::Windows::Forms::Control^ root) {
			System::Windows::Forms::Form^ form = dynamic_cast<System::Windows::Forms::Form^>(root);
			if (form != nullptr) form->Shown += gcnew System::EventHandler(&UiTheme::OnShown);
			for each (System::Windows::Forms::Control^ c in root->Controls) {
				System::String^ tag = dynamic_cast<System::String^>(c->Tag);
				const bool surface = tag != nullptr && (tag == L"card" || tag == L"soft" || tag == L"dark" || tag == L"pill");
				System::Windows::Forms::Button^ b = dynamic_cast<System::Windows::Forms::Button^>(c);
				if (b != nullptr) {
					s_rest[b] = gcnew array<System::Drawing::Color>{ b->BackColor, b->FlatAppearance->BorderColor };
					b->Paint += gcnew System::Windows::Forms::PaintEventHandler(&UiTheme::OnButtonPaint);
					b->Disposed += gcnew System::EventHandler(&UiTheme::OnDisposed);
					SetDoubleBuffered(b);
				}
				else if (surface) {
					c->Paint += gcnew System::Windows::Forms::PaintEventHandler(&UiTheme::OnSurfacePaint);
					SetDoubleBuffered(c);
				}
				else if (dynamic_cast<System::Windows::Forms::PictureBox^>(c) != nullptr ||
					dynamic_cast<System::Windows::Forms::Label^>(c) != nullptr ||
					(dynamic_cast<System::Windows::Forms::Panel^>(c) != nullptr && c->Dock == System::Windows::Forms::DockStyle::None)) {
					c->Paint += gcnew System::Windows::Forms::PaintEventHandler(&UiTheme::OnCornerPaint);
				}
				Attach(c);
			}
		}

		// Changes a themed button's resting look at runtime (e.g. a toggle switching to its "on" style).
		static void SetButtonColors(System::Windows::Forms::Button^ b, System::Drawing::Color back, System::Drawing::Color hover,
			System::Drawing::Color border, System::Drawing::Color fore) {
			s_rest[b] = gcnew array<System::Drawing::Color>{ back, border };
			b->FlatAppearance->MouseOverBackColor = hover;
			b->FlatAppearance->MouseDownBackColor = hover;
			b->ForeColor = fore;
			b->Invalidate();
		}

	private:
		static System::Collections::Generic::Dictionary<System::Windows::Forms::Button^, array<System::Drawing::Color>^>^ s_rest =
			gcnew System::Collections::Generic::Dictionary<System::Windows::Forms::Button^, array<System::Drawing::Color>^>();

		static void SetDoubleBuffered(System::Windows::Forms::Control^ c) {
			System::Reflection::PropertyInfo^ pi = System::Windows::Forms::Control::typeid->GetProperty(L"DoubleBuffered",
				System::Reflection::BindingFlags::Instance | System::Reflection::BindingFlags::NonPublic);
			if (pi != nullptr) pi->SetValue(c, true, nullptr);
		}

		// Windows only shows focus cues after keyboard navigation (Tab), not after a mouse click.
		static bool ShowsFocusCues(System::Windows::Forms::Control^ c) {
			System::Reflection::PropertyInfo^ pi = System::Windows::Forms::Control::typeid->GetProperty(L"ShowFocusCues",
				System::Reflection::BindingFlags::Instance | System::Reflection::BindingFlags::NonPublic);
			return pi != nullptr && safe_cast<bool>(pi->GetValue(c, nullptr));
		}

		// Colour the user actually sees behind a control (rounded surfaces paint over their BackColor).
		static System::Drawing::Color SurfaceOf(System::Windows::Forms::Control^ p) {
			if (p == nullptr) return System::Drawing::Color::FromArgb(250, 250, 249);
			System::String^ tag = dynamic_cast<System::String^>(p->Tag);
			if (tag == L"card") return Card();
			if (tag == L"dark") return Dark();
			if (tag == L"soft" || tag == L"pill") return p->ForeColor;
			return p->BackColor;
		}

		static System::Drawing::Drawing2D::GraphicsPath^ RoundRect(float x, float y, float w, float h, float r) {
			const float d = System::Math::Min(2.0f * r, System::Math::Min(w, h));
			System::Drawing::Drawing2D::GraphicsPath^ path = gcnew System::Drawing::Drawing2D::GraphicsPath();
			if (d <= 0.5f) {
				path->AddRectangle(System::Drawing::RectangleF(x, y, w, h));
				return path;
			}
			path->AddArc(x, y, d, d, 180, 90);
			path->AddArc(x + w - d, y, d, d, 270, 90);
			path->AddArc(x + w - d, y + h - d, d, d, 0, 90);
			path->AddArc(x, y + h - d, d, d, 90, 90);
			path->CloseFigure();
			return path;
		}

		static void OnSurfacePaint(System::Object^ sender, System::Windows::Forms::PaintEventArgs^ e) {
			System::Windows::Forms::Control^ c = safe_cast<System::Windows::Forms::Control^>(sender);
			System::String^ tag = safe_cast<System::String^>(c->Tag);
			if (c->Width <= 2 || c->Height <= 2) return;
			const float r = (tag == L"pill") ? c->Height / 2.0f : (tag == L"soft" ? 10.0f : 14.0f);
			System::Drawing::Drawing2D::GraphicsPath^ path = RoundRect(0.5f, 0.5f, c->Width - 1.5f, c->Height - 1.5f, r);
			System::Drawing::Color fill = (tag == L"card") ? Card() : (tag == L"dark" ? Dark() : c->ForeColor);
			e->Graphics->SmoothingMode = System::Drawing::Drawing2D::SmoothingMode::AntiAlias;
			System::Drawing::SolidBrush^ brush = gcnew System::Drawing::SolidBrush(fill);
			e->Graphics->FillPath(brush, path);
			delete brush;
			if (tag == L"card") {
				System::Drawing::Pen^ pen = gcnew System::Drawing::Pen(System::Drawing::Color::FromArgb(231, 229, 228));
				e->Graphics->DrawPath(pen, path);
				delete pen;
			}
			delete path;
		}

		// Paints the area outside a rounded rectangle in the surface colour => smooth rounded corners
		// for pictures, filled labels and swatches without touching what they draw inside.
		static void OnCornerPaint(System::Object^ sender, System::Windows::Forms::PaintEventArgs^ e) {
			System::Windows::Forms::Control^ c = safe_cast<System::Windows::Forms::Control^>(sender);
			System::Drawing::Color surface = SurfaceOf(c->Parent);
			const bool isPicture = dynamic_cast<System::Windows::Forms::PictureBox^>(c) != nullptr;
			if (!isPicture && c->BackColor.ToArgb() == surface.ToArgb()) return; // blends in, nothing to round
			const float r = isPicture ? 12.0f : 8.0f;
			System::Drawing::Drawing2D::GraphicsPath^ mask = gcnew System::Drawing::Drawing2D::GraphicsPath();
			mask->FillMode = System::Drawing::Drawing2D::FillMode::Alternate;
			mask->AddRectangle(System::Drawing::RectangleF(-1.0f, -1.0f, c->Width + 2.0f, c->Height + 2.0f));
			System::Drawing::Drawing2D::GraphicsPath^ inner = RoundRect(0.0f, 0.0f, static_cast<float>(c->Width), static_cast<float>(c->Height), r);
			mask->AddPath(inner, false);
			e->Graphics->SmoothingMode = System::Drawing::Drawing2D::SmoothingMode::AntiAlias;
			System::Drawing::SolidBrush^ brush = gcnew System::Drawing::SolidBrush(surface);
			e->Graphics->FillPath(brush, mask);
			delete brush;
			delete inner;
			delete mask;
		}

		static void OnButtonPaint(System::Object^ sender, System::Windows::Forms::PaintEventArgs^ e) {
			System::Windows::Forms::Button^ b = safe_cast<System::Windows::Forms::Button^>(sender);
			array<System::Drawing::Color>^ rest = nullptr;
			if (!s_rest->TryGetValue(b, rest)) return;
			System::Drawing::Graphics^ g = e->Graphics;
			g->Clear(SurfaceOf(b->Parent));

			const bool hover = b->Enabled && b->ClientRectangle.Contains(b->PointToClient(System::Windows::Forms::Control::MousePosition));
			const bool focusRing = b->Enabled && b->Focused && ShowsFocusCues(b);
			System::Drawing::Color fill = rest[0];
			System::Drawing::Color border = rest[1];
			System::Drawing::Color text = b->ForeColor;
			if (!b->Enabled) {
				fill = System::Drawing::Color::FromArgb(245, 245, 244);
				border = System::Drawing::Color::FromArgb(231, 229, 228);
				text = System::Drawing::Color::FromArgb(168, 162, 158);
			}
			else if (hover) {
				const bool pressed = System::Windows::Forms::Control::MouseButtons == System::Windows::Forms::MouseButtons::Left;
				fill = pressed ? b->FlatAppearance->MouseDownBackColor : b->FlatAppearance->MouseOverBackColor;
			}

			g->SmoothingMode = System::Drawing::Drawing2D::SmoothingMode::AntiAlias;
			const float inset = focusRing ? 1.5f : 0.5f;
			System::Drawing::Drawing2D::GraphicsPath^ path = RoundRect(inset, inset, b->Width - 2 * inset - 1.0f, b->Height - 2 * inset - 1.0f, 10.0f);
			System::Drawing::SolidBrush^ brush = gcnew System::Drawing::SolidBrush(fill);
			g->FillPath(brush, path);
			System::Drawing::Pen^ pen = gcnew System::Drawing::Pen(focusRing ? Gold() : border, focusRing ? 2.0f : 1.0f);
			g->DrawPath(pen, path);
			System::Windows::Forms::TextRenderer::DrawText(g, b->Text, b->Font, b->ClientRectangle, text,
				System::Windows::Forms::TextFormatFlags::HorizontalCenter | System::Windows::Forms::TextFormatFlags::VerticalCenter |
				System::Windows::Forms::TextFormatFlags::SingleLine | System::Windows::Forms::TextFormatFlags::EndEllipsis);
			delete pen;
			delete brush;
			delete path;
		}

		// Windows focuses the first button on open; clear it so the first button does not look selected.
		static void OnShown(System::Object^ sender, System::EventArgs^) {
			safe_cast<System::Windows::Forms::Form^>(sender)->ActiveControl = nullptr;
		}

		static void OnDisposed(System::Object^ sender, System::EventArgs^) {
			s_rest->Remove(safe_cast<System::Windows::Forms::Button^>(sender));
		}
	};
}
