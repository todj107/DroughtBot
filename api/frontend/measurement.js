import {update, deletes, read} from "./api.js";
import {
    el, cell, edit_button, action_button, download_csv, format_datetime, get_param, open_form, render_nav
} from "./ui.js";

const plant_id = Number(get_param("plant_id"));
const serie_id = get_param("serie_id");

function edit_measurement(measurement) {
    open_form({
        title: `Edit measurement ${measurement.id}`,
        only_changed: true,
        fields: [
            {name: "start_weight", label: "Start weight", value: measurement.start_weight, number: true},
            {name: "water_added", label: "Water added", value: measurement.water_added, number: true},
        ],
        on_submit: async (values) => {
            if (Object.keys(values).length === 0) return null;
            const result = await update(`/measurements/${measurement.id}`, values);
            if (!result) return "Could not update measurement";
            get_measurements();
            return null;
        },
        on_delete: async () => {
            const result = await deletes(`/measurements/${measurement.id}`);
            if (!result) return "Could not delete measurement";
            get_measurements();
            return null;
        },
    });
}

function export_measurements(measurements) {
    download_csv(
        `plant_${plant_id}_measurements.csv`,
        ["id", "plant_id", "start_weight", "water_added", "measured_at", "plant_area_cm2"],
        measurements.map((m) => [m.id, m.plant_id, m.start_weight, m.water_added, m.measured_at, m.plant_area_cm2])
    );
}

function add_thumbnail(row, measurement) {
    if (!measurement.image_id) return;

    const link = el("a", "thumbnail");
    link.href = `./image.html?measurement_id=${measurement.id}`;
    const image = el("img");
    image.src = `/images/${measurement.image_id}/file`;
    image.alt = `Measurement ${measurement.id}`;
    link.appendChild(image);
    row.appendChild(link);
}

async function get_measurements() {
    const measurements = (await read(`/plants/${plant_id}/measurements`)) ?? [];
    const latest = measurements.reduce((a, m) => (a && a > m.measured_at ? a : m.measured_at), null);

    const header = document.getElementById("panel_header");
    header.replaceChildren(
        el("span", "", `Plant ${plant_id}`),
        el("span", "", `${measurements.length} measurements`),
        el("span", "", format_datetime(latest)),
        el("div", "header_actions")
    );
    header.lastChild.appendChild(action_button("Export", () => export_measurements(measurements), true));

    const list = document.getElementById("item_list");
    list.replaceChildren();

    if (measurements.length === 0) {
        list.appendChild(el("p", "empty", "No measurements for this plant"));
        return;
    }

    for (const measurement of measurements) {
        const row = el("div", "row");
        row.append(
            cell("", `Measurement ${measurement.id}`, "primary"),
            cell("Start weight", measurement.start_weight),
            cell("Water added", measurement.water_added),
            cell("Measured", format_datetime(measurement.measured_at)),
            cell("Leaf area", measurement.plant_area_cm2 === null ? null : `${measurement.plant_area_cm2.toFixed(1)} cm²`),
            edit_button(() => edit_measurement(measurement))
        );
        list.appendChild(row);
        add_thumbnail(row, measurement);
    }
}

render_nav(serie_id ? `./plant.html#serie_id=${serie_id}` : null);
get_measurements();
