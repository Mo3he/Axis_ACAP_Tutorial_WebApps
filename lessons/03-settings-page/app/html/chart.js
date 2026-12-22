// Draws the measurements as a line in an SVG picture, without a library.

const WIDTH = 600;
const HEIGHT = 160;

function add(svg, tag, attributes) {
  const element = document.createElementNS("http://www.w3.org/2000/svg", tag);
  for (const [name, value] of Object.entries(attributes)) element.setAttribute(name, value);
  svg.append(element);
}

export function draw(svg, history, limit) {
  const top = Math.max(limit, ...history.map((values) => values.load)) * 1.1;
  const y = (load) => HEIGHT - (load / top) * HEIGHT;
  const x = (index) => (index / Math.max(history.length - 1, 1)) * WIDTH;

  svg.replaceChildren();
  add(svg, "line", { class: "limit", x1: 0, x2: WIDTH, y1: y(limit), y2: y(limit) });
  const points = history.map((values, index) => `${x(index)},${y(values.load)}`);
  add(svg, "polyline", { class: "values", points: points.join(" ") });
}
