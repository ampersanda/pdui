# LaTeX in pdui

`pdui_math` is a widget with a formula, and `pdui_canvas_math` draws one with its
middle at a point on a canvas:

```c
pdui_math(arena, "x = \\frac{-b \\pm \\sqrt{b^2 - 4ac}}{2a}", font, small, 1.0f);
pdui_canvas_math(canvas, "\\theta", 40, 20, font, small, 1.0f);
```

In C, write each `\` twice. The last argument goes from 0 to 1 to write the
formula from left to right. `small` is the font for powers and limits.

![Greek letters, operators, a sum, an integral, brackets, a root and accents](site/img/pdui_math_symbols.png)

| | Commands |
|---|---|
| Greek | `\alpha \beta \gamma \delta \epsilon \theta \lambda \mu \pi \rho \sigma \tau \phi \omega \Gamma \Delta \Sigma \Omega` |
| Signs | `\times \div \cdot \pm \le \ge \ne \approx \in \to \Rightarrow` |
| Others | `\partial \nabla \infty \circ`, as in `90^\circ` |
| Powers and indices | `x^2`, `x_i`, `x_i^{n+1}` |
| Fractions and roots | `\frac{a}{b}`, `\sqrt{a}` |
| With limits | `\sum_{i=1}^n`, `\prod`, `\int_0^1`, `\lim_{x \to 0}` |
| Growing brackets | `\left( \right)`, also with `[ ]`, `\|` and `.` for none |
| Accents | `\bar{x}`, `\vec{x}`, `\hat{x}` |
| Words | `\text{if}`. Other names, such as `\sin`, are written out |

The symbols are drawn as lines, so they work with any font and size.

## Differences from LaTeX

- Spaces stay as typed, except one after a letter such as `\pi`. LaTeX ignores
  them and adds its own.
- Letters are not slanted.
- There are no matrices, no colors and no lines below each other. Use
  `pdui_column` for those.
- Groups go up to 6 deep. Deeper ones are left out.
