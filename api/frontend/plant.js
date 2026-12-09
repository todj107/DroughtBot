import {create, update, deletes, read} from "./api.js";
import {
    el, cell, edit_button, action_button, download_csv, format_date, get_param, open_form, render_nav
} from "./ui.js";

const serie_id = Number(get_param("serie_id"));
let serie = null;

function edit_plant(plant) {
    open_form({
        title: `Edit plant ${plant.id}`,
        only_changed: true,
        fields: [
            {name: "serie_id", label: "Serie ID", value: plant.serie_id, number: true},
            {name: "qr_code", label: "QR-code", value: plant.qr_code},
            {name: "target_weight", label: "Target weight", value: plant.target_weight, number: true},
            {name: "plant_type", label: "Plant type", value: plant.plant_type},
        ],
        on_submit: async (values) => {
            if (Object.keys(values).length === 0) return null;
            const result = await update(`/plants/${plant.id}`, values);
            if (!result) return "Could not update plant";
            get_plants();
            return null;
        },
        on_delete: async () => {
            const result = await deletes(`/plants/${plant.id}`);
            if (!result) return "Could not delete plant";
            get_plants();
            return null;
        },
    });
}

function add_plants() {
    open_form({
        title: "Add plants",
        submit_label: "Add",
        fields: [
            {name: "amount", label: "Number of plants", value: 1, number: true, required: true},
            {name: "qr_code", label: "QR-code"},
            {name: "target_weight", label: "Target weight", number: true, required: true},
            {name: "plant_type", label: "Plant type"},
        ],
        on_submit: async ({amount, ...data}) => {
            if (!Number.isInteger(amount) || amount < 1) return "Number of plants must be a positive integer";
            if (amount > 1 && data.qr_code) return "QR-codes must be unique, leave it empty when adding several plants";

            let created = 0;
            for (let i = 0; i < amount; i++) {
                if (!(await create("/plants", {...data, serie_id}))) break;
                created++;
            }

            await get_plants();
            return created === amount ? null : `Created ${created} of ${amount} plants, then an error occurred`;
        },
    });
}

function export_plants(plants) {
    download_csv(
        `${serie ? serie.name : `serie_${serie_id}`}_plants.csv`,
        ["id", "serie_id", "qr_code", "target_weight", "plant_type"],
        plants.map((p) => [p.id, p.serie_id, p.qr_code, p.target_weight, p.plant_type])
    );
}

async function get_plants() {
    if (!serie) {
        serie = ((await read("/series")) ?? []).find((s) => s.id === serie_id) ?? null;
    }
    const plants = (await read(`/series/${serie_id}/plants`)) ?? [];

    const actions = el("div", "header_actions");
    actions.append(
        action_button("Add plant", add_plants),
        action_button("Export", () => export_plants(plants), true)
    );

    const header = document.getElementById("panel_header");
    header.replaceChildren(
        el("span", "", serie ? serie.name : `Serie ${serie_id}`),
        el("span", "", `${plants.length} plants`),
        el("span", "", serie ? format_date(serie.created_at) : "-"),
        actions
    );

    const list = document.getElementById("item_list");
    list.replaceChildren();

    if (plants.length === 0) {
        list.appendChild(el("p", "empty", "No plants in this serie"));
        return;
    }

    for (const plant of plants) {
        const row = el("div", "row link");
        row.append(
            cell("", `Plant ${plant.id}`, "primary"),
            cell("QR", plant.qr_code),
            cell("Target", plant.target_weight),
            cell("Type", plant.plant_type),
            edit_button(() => edit_plant(plant))
        );
        row.addEventListener("click", () => {
            window.location.href = `./measurement.html#plant_id=${plant.id}&serie_id=${serie_id}`;
        });
        list.appendChild(row);
    }
}

render_nav(serie_id ? `./plant.html#serie_id=${serie_id}` : null);
get_plants();
