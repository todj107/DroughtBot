import {create} from "./api.js";

const EXPORT_ICON = `<svg viewBox="0 0 24 24" width="16" height="16" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><path d="M12 15V3"/><path d="M7.5 7.5 12 3l4.5 4.5"/><path d="M5 12v7a2 2 0 0 0 2 2h10a2 2 0 0 0 2-2v-7"/></svg>`;

export function get_param(name) {
    return new URLSearchParams(window.location.hash.slice(1)).get(name);
}

export function el(tag, class_name, text) {
    const node = document.createElement(tag);
    if (class_name) node.className = class_name;
    if (text !== undefined) node.textContent = text;
    return node;
}

function parse_date(value) {
    return new Date(/(Z|[+-]\d\d:?\d\d)$/.test(value) ? value : `${value}Z`);
}

export function format_date(value) {
    return value ? parse_date(value).toLocaleDateString("sv-SE") : "-";
}

export function format_datetime(value) {
    return value ? parse_date(value).toLocaleString("sv-SE") : "-";
}

export function cell(label, value, class_name) {
    const node = el("span", `cell ${class_name ?? ""}`.trim(), value ?? "-");
    node.dataset.label = label;
    return node;
}

export function edit_button(on_click) {
    const button = el("button", "edit_button", "edit");
    button.type = "button";
    button.addEventListener("click", (event) => {
        event.stopPropagation();
        on_click();
    });
    return button;
}

export function action_button(label, on_click, with_icon) {
    const button = el("button", "action_button");
    button.type = "button";
    if (with_icon) button.innerHTML = EXPORT_ICON;
    button.append(label);
    button.addEventListener("click", on_click);
    return button;
}

export function download_csv(filename, headers, rows) {
    const escape = (value) => {
        const text = value === null || value === undefined ? "" : String(value);
        return /[",\r\n]/.test(text) ? `"${text.replace(/"/g, '""')}"` : text;
    };
    const content = [headers, ...rows].map((row) => row.map(escape).join(",")).join("\r\n");
    const url = URL.createObjectURL(new Blob(["\ufeff" + content], {type: "text/csv;charset=utf-8"}));

    const link = el("a");
    link.href = url;
    link.download = filename.replace(/[^\w.-]+/g, "_");
    document.body.appendChild(link);
    link.click();
    link.remove();
    setTimeout(() => URL.revokeObjectURL(url), 1000);
}

export function open_form({title, fields, submit_label = "Save", only_changed = false, on_submit, on_delete}) {
    const dialog = el("dialog", "form_dialog");
    const form = el("form");
    form.appendChild(el("h2", "", title));

    const inputs = fields.map((field) => {
        const label = el("label", "", field.label);
        const input = el("input");
        input.type = "text";
        input.value = field.value ?? "";
        label.appendChild(input);
        form.appendChild(label);
        return {field, input};
    });

    const message = el("p", "form_message");
    form.appendChild(message);

    const actions = el("div", "form_actions");
    const close = () => {
        dialog.close();
        dialog.remove();
    };

    if (on_delete) {
        const remove = el("button", "danger_button", "Delete");
        remove.type = "button";
        remove.addEventListener("click", async () => {
            if (!confirm("Delete this item and everything that belongs to it?")) return;
            const error = await on_delete();
            if (error) {
                message.textContent = error;
                return;
            }
            close();
        });
        actions.appendChild(remove);
    }

    const cancel = el("button", "", "Cancel");
    cancel.type = "button";
    cancel.addEventListener("click", close);
    actions.appendChild(cancel);
    actions.appendChild(el("button", "primary_button", submit_label));
    form.appendChild(actions);

    form.addEventListener("submit", async (event) => {
        event.preventDefault();
        const values = {};
        for (const {field, input} of inputs) {
            const raw = input.value.trim();
            if (raw === "") {
                if (field.required) {
                    message.textContent = `${field.label} is required`;
                    return;
                }
                continue;
            }
            if (only_changed && raw === String(field.value ?? "")) continue;

            const value = field.number ? Number(raw) : raw;
            if (field.number && Number.isNaN(value)) {
                message.textContent = `${field.label} must be a number`;
                return;
            }
            values[field.name] = value;
        }

        const error = await on_submit(values);
        if (error) {
            message.textContent = error;
            return;
        }
        close();
    });

    dialog.addEventListener("cancel", () => dialog.remove());
    dialog.appendChild(form);
    document.body.appendChild(dialog);
    dialog.showModal();
}

export function render_nav(view_series_href, on_series_added) {
    const header = document.getElementById("nav");

    const logo = el("a", "logo");
    logo.href = "./index.html";
    const image = el("img");
    image.src = "./BLACK-BG_LOGO.png";
    image.alt = "DroughtBot";
    logo.appendChild(image);

    const links = el("nav");

    const view = el("a", "", view_series_href ? "view series" : "all series");
    view.href = view_series_href ?? "./index.html";

    const add = el("a", "", "add series");
    add.href = "#";
    add.addEventListener("click", (event) => {
        event.preventDefault();
        open_form({
            title: "Add series",
            submit_label: "Add",
            fields: [{name: "name", label: "Name", required: true}],
            on_submit: async (values) => {
                const result = await create("/series", values);
                if (!result) return "Could not create series";
                if (on_series_added) on_series_added();
                else window.location.href = "./index.html";
                return null;
            },
        });
    });

    const analysis = el("a", "", "image analysis");
    const analysis_serie = get_param("serie_id");
    analysis.href = `./analysis.html${analysis_serie ? `#serie_id=${analysis_serie}` : ""}`;

    links.append(view, add, analysis);
    header.replaceChildren(logo, links);
}
