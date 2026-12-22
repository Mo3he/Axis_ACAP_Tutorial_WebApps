// Talks to the app. The addresses are relative: the page is
// /local/web_page/index.html, so "api/settings" is /local/web_page/api/settings.

async function call(path, options) {
  const response = await fetch(`api/${path}`, options);
  const answer = await response.json().catch(() => ({}));
  if (!response.ok) throw new Error(answer.error ?? `The camera answered ${response.status}`);
  return answer;
}

export const getHistory = () => call("history");
export const getSettings = () => call("settings");
export const saveSettings = (settings) =>
  call("settings", {
    method: "POST",
    headers: { "Content-Type": "application/json" },
    body: JSON.stringify(settings),
  });

// Calls onValues for each new measurement. The browser connects again by itself
// when the connection is lost, for example because the app restarts.
export function watch(onValues, onState) {
  const events = new EventSource("api/live");
  events.onopen = () => onState(true);
  events.onmessage = (event) => onValues(JSON.parse(event.data));
  events.onerror = () => {
    onState(false);
    // After an error answer the browser gives up, so start again ourselves.
    if (events.readyState === EventSource.CLOSED) setTimeout(() => watch(onValues, onState), 3000);
  };
}
