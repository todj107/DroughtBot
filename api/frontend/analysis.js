import {read} from "./api.js";
import {el, cell, action_button, download_csv, format_datetime, get_param, render_nav} from "./ui.js";

async function load() {
    const series = (await read("/series")) ?? [];
    const header = document.getElementById("panel_header");
    const list = document.getElementById("item_list");

    if (series.length === 0) {
        render_nav(null);
        header.replaceChildren(el("span", "", "Image analysis"));
        list.replaceChildren(el("p", "empty", "No series yet"));
        return;
    }

    const requested = Number(get_param("serie_id"));
    const serie = series.find((s) => s.id === requested) ?? series[0];
    render_nav(`./plant.html#serie_id=${serie.id}`);

    const results = (await read(`/series/${serie.id}/analysis`)) ?? [];
    const areas = results.map((r) => r.plant_area_cm2).filter((a) => a !== null);
    const mean_area = areas.length ? areas.reduce((sum, a) => sum + a, 0) / areas.length : null;

    const select = el("select", "serie_select");
    for (const s of series) {
        const option = el("option", "", s.name);
        option.value = s.id;
        option.selected = s.id === serie.id;
        select.appendChild(option);
    }
    select.addEventListener("change", () => {
        window.location.hash = `serie_id=${select.value}`;
    });

    const actions = el("div", "header_actions");
    actions.appendChild(action_button("Export", () => export_results(serie, results), true));

    header.replaceChildren(
        select,
        el("span", "", `${results.length} images`),
        el("span", "", `Avg leaf area ${mean_area === null ? "-" : `${mean_area.toFixed(1)} cm²`}`),
        actions
    );

    list.replaceChildren();
    if (results.length === 0) {
        list.appendChild(el("p", "empty", "No images in this serie"));
        return;
    }

    for (const result of results) {
        const row = el("div", "row");

        const thumbnail = el("a", "thumbnail");
        thumbnail.href = `./image.html?measurement_id=${result.measurement_id}`;
        const image = el("img");
        image.src = `/images/${result.image_id}/file`;
        image.alt = `Measurement ${result.measurement_id}`;
        image.loading = "lazy";
        thumbnail.appendChild(image);

        row.append(
            thumbnail,
            cell("", `Plant ${result.plant_id}`, "primary"),
            cell("Measured", format_datetime(result.measured_at)),
            cell("Leaf area", result.plant_area_cm2 === null ? null : `${result.plant_area_cm2.toFixed(1)} cm²`),
            cell("ExG", result.mean_exg === null ? null : result.mean_exg.toFixed(3))
        );
        if (result.analysis_error) {
            row.appendChild(el("span", "row_error", result.analysis_error));
        }
        list.appendChild(row);
    }
}

function export_results(serie, results) {
    download_csv(
        `${serie.name}_analysis.csv`,
        ["plant_id", "qr_code", "plant_type", "measurement_id", "measured_at", "plant_area_cm2", "mean_exg", "analysis_error"],
        results.map((r) => [
            r.plant_id, r.qr_code, r.plant_type, r.measurement_id, r.measured_at,
            r.plant_area_cm2, r.mean_exg, r.analysis_error,
        ])
    );
}

window.addEventListener("hashchange", load);
load();
