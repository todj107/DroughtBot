import {update, deletes, read} from "./api.js";
import {el, cell, edit_button, format_date, open_form, render_nav} from "./ui.js";

function edit_series(serie) {
    open_form({
        title: `Edit ${serie.name}`,
        only_changed: true,
        fields: [{name: "name", label: "Name", value: serie.name, required: true}],
        on_submit: async (values) => {
            if (Object.keys(values).length === 0) return null;
            const result = await update(`/series/${serie.id}`, values);
            if (!result) return "Could not update series";
            get_series();
            return null;
        },
        on_delete: async () => {
            const result = await deletes(`/series/${serie.id}`);
            if (!result) return "Could not delete series";
            get_series();
            return null;
        },
    });
}

async function get_series() {
    const series = (await read("/series")) ?? [];
    const counts = await Promise.all(
        series.map(async (serie) => ((await read(`/series/${serie.id}/plants`)) ?? []).length)
    );

    const header = document.getElementById("panel_header");
    header.replaceChildren(el("span", "", "All series"), el("span", "", `${series.length} series`));

    const list = document.getElementById("item_list");
    list.replaceChildren();

    if (series.length === 0) {
        list.appendChild(el("p", "empty", "No series yet"));
        return;
    }

    series.forEach((serie, index) => {
        const row = el("div", "row link");
        row.append(
            cell("", serie.name, "primary"),
            cell("Created", format_date(serie.created_at)),
            cell("Plants", counts[index]),
            edit_button(() => edit_series(serie))
        );
        row.addEventListener("click", () => {
            window.location.href = `./plant.html#serie_id=${serie.id}`;
        });
        list.appendChild(row);
    });
}

render_nav(null, get_series);
get_series();
