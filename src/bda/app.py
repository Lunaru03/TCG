import json
import os
import sys
import pandas as pd
import plotly.express as px
import streamlit as st

#Permite ejecutar directamente con: streamlit run src/bda/app.py
RUTA_ACTUAL = os.path.dirname(os.path.abspath(__file__))
if RUTA_ACTUAL not in sys.path:
    sys.path.insert(0, RUTA_ACTUAL)

import analytics
import db as tcg_db
from db import (
    EFECTOS_VALIDOS,
    ErrorBD,
    KEYWORDS_VALIDAS,
    OBJETIVOS_VALIDOS,
    TIPOS_CARTA,
)

st.set_page_config(
    page_title="Conclave TCG - Analitica de Metagame (BDA)",
    layout="wide",
    initial_sidebar_state="expanded",
)


def init_estado():
    defaults = {
        "mongo_client": None,
        "mongo_db": None,
        "usuario_activo": None,
        "roles_activos": [],
    }
    for k, v in defaults.items():
        if k not in st.session_state:
            st.session_state[k] = v


def cerrar_sesion():
    tcg_db.cerrar_conexion(st.session_state.mongo_client)
    st.session_state.mongo_client = None
    st.session_state.mongo_db = None
    st.session_state.usuario_activo = None
    st.session_state.roles_activos = []


def pantalla_login():
    st.title("Conclave de las Cuatro Sendas — Analitica de Metagame")
    st.caption("Sistema NoSQL sobre MongoDB con RBAC, validacion $jsonSchema y telemetria del motor C/Raylib")

    col1, col2 = st.columns([1.2, 1])
    with col1:
        with st.form("form_login"):
            st.subheader("Iniciar sesion en MongoDB (`tcg_db`)")
            usuario = st.text_input("Usuario", value="tcg_admin")
            password = st.text_input("Contrasena", type="password", value="AdminTcg2026!")
            host = st.text_input("Host", value=os.getenv("MONGO_HOST", "localhost"))
            port = st.text_input("Puerto", value=os.getenv("MONGO_PORT", "27017"))
            entrar = st.form_submit_button("Conectar", use_container_width=True, type="primary")

        if entrar:
            try:
                client, database, roles = tcg_db.conectar_mongo(usuario, password, host=host, port=port)
                st.session_state.mongo_client = client
                st.session_state.mongo_db = database
                st.session_state.usuario_activo = usuario.strip()
                st.session_state.roles_activos = roles
                st.rerun()
            except ErrorBD as err:
                st.error(str(err))

    with col2:
        st.info(
            "**Roles configurados en RBAC (`tcg_db`):**\n\n"
            "- **`tcg_admin`** (`readWrite`): Lectura, analitica, CRUD de cartas/mazos e ingesta de logs JSON.\n"
            "- **`tcg_analista`** (`read`): Solo consulta y analitica. Cualquier escritura sera rechazada por MongoDB con codigo 13 (`not authorized`)."
        )


def selector_efecto(etiqueta, clave_prefix, actual=None):
    actual = actual or {}
    c1, c2, c3 = st.columns([2, 2, 1])
    opciones_ef = ["(Ninguno)"] + EFECTOS_VALIDOS
    idx_ef = opciones_ef.index(actual["efecto"]) if actual.get("efecto") in EFECTOS_VALIDOS else 0
    ef = c1.selectbox(f"{etiqueta} - Efecto", opciones_ef, index=idx_ef, key=f"{clave_prefix}_ef")

    idx_obj = OBJETIVOS_VALIDOS.index(actual["objetivo"]) if actual.get("objetivo") in OBJETIVOS_VALIDOS else 0
    obj = c2.selectbox(f"{etiqueta} - Objetivo", OBJETIVOS_VALIDOS, index=idx_obj, key=f"{clave_prefix}_obj")
    val = c3.number_input(f"{etiqueta} - Valor", min_value=0, max_value=20, value=int(actual.get("valor", 0)), key=f"{clave_prefix}_val")

    if ef == "(Ninguno)":
        return None
    return {"efecto": ef, "objetivo": obj, "valor": int(val)}


def tab_metagame(db, origen):
    kpis = analytics.kpis_generales(db, origen)
    c1, c2, c3, c4, c5 = st.columns(5)
    c1.metric("Partidas analizadas", f"{kpis['total_partidas']:,}")
    c2.metric("Eventos procesados", f"{kpis['total_eventos']:,}")
    c3.metric("Duracion promedio", f"{kpis['turnos_promedio']} turnos")
    c4.metric("Winrate Jugador 1", f"{kpis['winrate_j1']}%")
    c5.metric("Partidas reales (C)", kpis["partidas_reales"])

    st.divider()

    winrates = analytics.pipeline_winrate_mazos(db, origen)
    if not winrates:
        st.warning("No hay partidas registradas para el filtro seleccionado.")
        return

    df_wr = pd.DataFrame(winrates)
    col_izq, col_der = st.columns([1.15, 1])

    with col_izq:
        st.subheader("Winrate por arquetipo de mazo")
        fig_wr = px.bar(
            df_wr,
            x="winrate",
            y="nombre",
            orientation="h",
            color="winrate",
            color_continuous_scale="RdYlGn",
            range_color=[30, 70],
            text="winrate",
            hover_data=["partidas", "victorias", "turnos_prom", "hp_prom_victoria"],
            labels={"winrate": "Winrate (%)", "nombre": "Arquetipo"},
        )
        fig_wr.update_traces(texttemplate="%{text}%", textposition="outside")
        fig_wr.update_layout(yaxis={"categoryorder": "total ascending"}, coloraxis_showscale=False, height=390)
        st.plotly_chart(fig_wr, use_container_width=True)

    with col_der:
        st.subheader("Resumen numerico por mazo")
        st.dataframe(
            df_wr[["mazo_id", "nombre", "partidas", "victorias", "winrate", "turnos_prom", "hp_prom_victoria"]],
            use_container_width=True,
            hide_index=True,
        )

    st.divider()
    st.subheader("Matriz de enfrentamientos cruzados (Winrate % fila vs columna)")
    matchups = analytics.pipeline_matriz_matchups(db, origen)
    if matchups:
        df_mu = pd.DataFrame(matchups)
        pivot = df_mu.pivot(index="mazo_propio", columns="mazo_rival", values="winrate")
        fig_mu = px.imshow(
            pivot,
            text_auto=".1f",
            color_continuous_scale="RdYlGn",
            zmin=25,
            zmax=75,
            aspect="auto",
            labels={"x": "Mazo rival", "y": "Mazo evaluado", "color": "Winrate %"},
        )
        fig_mu.update_layout(height=420)
        st.plotly_chart(fig_mu, use_container_width=True)


def tab_cartas_tablero(db, origen):
    st.subheader("Impacto individual de cartas (Played Winrate)")
    f1, f2, f3 = st.columns([1.5, 1, 1])
    tipo_f = f1.selectbox("Filtrar por faccion / tipo", ["TODAS"] + TIPOS_CARTA)
    min_p = f2.slider("Minimo de partidas jugadas", 1, 50, 5)
    top_n = f3.slider("Mostrar top N cartas", 5, 50, 20)

    impacto = analytics.pipeline_impacto_cartas(db, origen=origen, tipo_filtro=tipo_f, min_partidas=min_p, limite=top_n)
    if impacto:
        df_imp = pd.DataFrame(impacto)
        fig_imp = px.scatter(
            df_imp,
            x="usos_totales",
            y="played_winrate",
            size="partidas_jugadas",
            color="tipo",
            hover_name="nombre",
            hover_data=["costo", "turno_promedio", "partidas_jugadas"],
            labels={"usos_totales": "Usos totales", "played_winrate": "Played Winrate (%)"},
        )
        fig_imp.add_hline(y=50.0, line_dash="dash", line_color="gray")
        fig_imp.update_layout(height=380)
        st.plotly_chart(fig_imp, use_container_width=True)
        st.dataframe(df_imp, use_container_width=True, hide_index=True)
    else:
        st.info("No hay suficientes registros con ese minimo de partidas.")

    st.divider()
    col_a, col_b = st.columns(2)
    tab_data = analytics.pipeline_tablero_y_letalidad(db, origen)

    with col_a:
        st.subheader("Mapa de calor del tablero 2x4 (invocaciones)")
        matriz = [[0, 0, 0, 0], [0, 0, 0, 0]]
        for item in tab_data["casillas"]:
            matriz[item["fila"]][item["col"]] = item["invocaciones"]
        df_grid = pd.DataFrame(matriz, index=["Frontlane (Fila 0)", "Backlane (Fila 1)"], columns=["Col 0", "Col 1", "Col 2", "Col 3"])
        fig_grid = px.imshow(df_grid, text_auto=True, color_continuous_scale="Blues", aspect="auto")
        fig_grid.update_layout(height=310)
        st.plotly_chart(fig_grid, use_container_width=True)

    with col_b:
        st.subheader("Dano total por causa y objetivo")
        if tab_data["dano_por_causa"]:
            df_dano = pd.DataFrame(tab_data["dano_por_causa"])
            fig_dano = px.bar(
                df_dano,
                x="causa",
                y="dano_total",
                color="objetivo",
                barmode="group",
                labels={"causa": "Causa del evento", "dano_total": "Dano acumulado"},
            )
            fig_dano.update_layout(height=310)
            st.plotly_chart(fig_dano, use_container_width=True)

    st.divider()
    st.subheader("Analitica de Pila LIFO (Cartas Flash / Instantaneas) y Curva del Catalogo")
    lifo = analytics.pipeline_pila_lifo(db, origen)
    cat_est = analytics.pipeline_catalogo_estructural(db)

    c_l1, c_l2, c_l3 = st.columns(3)
    with c_l1:
        if lifo["top_reacciones"]:
            df_lifo = pd.DataFrame(lifo["top_reacciones"])
            fig_l = px.bar(
                df_lifo.head(8),
                x="usos_lifo",
                y="nombre",
                orientation="h",
                color="winrate_reaccion",
                color_continuous_scale="Viridis",
                labels={"usos_lifo": "Respuestas en pila", "nombre": "Carta"},
                title="Top reacciones en pila LIFO",
            )
            fig_l.update_layout(yaxis={"categoryorder": "total ascending"}, height=320)
            st.plotly_chart(fig_l, use_container_width=True)
    with c_l2:
        if lifo["por_ventana_turno"]:
            etiquetas_t = {1: "T1-T2", 3: "T3-T4", 5: "T5-T6", 7: "T7-T8", 9: "T9-T11", 12: "T12-T24", "25+": "T25+"}
            df_vt = pd.DataFrame([
                {"ventana": etiquetas_t.get(x["_id"], str(x["_id"])), "reacciones": x["reacciones"]}
                for x in lifo["por_ventana_turno"]
            ])
            fig_vt = px.bar(df_vt, x="ventana", y="reacciones", title="Reacciones LIFO por turno ($bucket)")
            fig_vt.update_layout(height=320)
            st.plotly_chart(fig_vt, use_container_width=True)
    with c_l3:
        if cat_est["curva_mana"]:
            etiquetas_m = {0: "0", 1: "1", 2: "2", 3: "3", 4: "4", 5: "5+", "10+": "10+"}
            df_cm = pd.DataFrame([
                {"mana": etiquetas_m.get(x["_id"], str(x["_id"])), "cartas": x["cartas"]}
                for x in cat_est["curva_mana"]
            ])
            fig_cm = px.bar(df_cm, x="mana", y="cartas", title="Curva de mana del catalogo ($bucket)")
            fig_cm.update_layout(height=320)
            fig_cm.update_xaxes(type="category")
            st.plotly_chart(fig_cm, use_container_width=True)


def tab_crud_cartas(db):
    st.subheader("Catalogo de Cartas (CRUD + validacion polimorfica $jsonSchema)")

    f_tipo, f_busq = st.columns([1, 2])
    tipo_sel = f_tipo.selectbox("Tipo", ["TODAS"] + TIPOS_CARTA, key="crud_filtro_tipo")
    busq = f_busq.text_input("Buscar por nombre", key="crud_busq")
    cartas = tcg_db.listar_cartas(db, tipo=tipo_sel, busqueda=busq)

    filas = []
    for c in cartas:
        d = c.get("datos", {})
        resumen = ""
        if c["tipo"] == "CRIATURA":
            kw = ", ".join(d.get("keywords", [])) or "-"
            resumen = f"ATK {d['ataque_base']} / HP {d['vida_base']} / ESC {d['generacion_escudo_base']} | KW: {kw}"
        elif c["tipo"] in ("HECHIZO_OFENSIVO", "HECHIZO_UTILIDAD"):
            acc = d.get("accion", {})
            resumen = f"{'Instantaneo' if d.get('es_instantaneo') else 'Normal'} | {acc.get('efecto')} ({acc.get('valor')})"
        else:
            resumen = f"{'Flash' if d.get('flash') else 'Normal'} | Activa: {d.get('costo_activa', 0)} mana"

        filas.append({
            "_id": c["_id"],
            "nombre": c["nombre"],
            "tipo": c["tipo"],
            "costo": c["costo"],
            "resumen": resumen,
            "textbox": c["textbox"],
        })
    st.dataframe(pd.DataFrame(filas), use_container_width=True, hide_index=True, height=280)

    col_crear, col_editar = st.columns(2)

    with col_crear:
        st.markdown("### Crear nueva carta")
        nuevo_tipo = st.selectbox("Tipo de carta", TIPOS_CARTA, key="new_tipo")
        nuevo_id = st.number_input("ID sugerido", min_value=1, value=tcg_db.siguiente_id(db, "cartas"), key="new_id")
        nuevo_nombre = st.text_input("Nombre de la carta", key="new_nom")
        nuevo_costo = st.number_input("Costo de mana", min_value=0, max_value=10, value=2, key="new_costo")
        nuevo_txt = st.text_area("Textbox", value="Efecto de prueba en el Conclave.", height=70, key="new_txt")

        datos_doc = {}
        if nuevo_tipo == "CRIATURA":
            s1, s2, s3 = st.columns(3)
            atk = s1.number_input("ATK", min_value=0, max_value=15, value=2, key="new_atk")
            hp = s2.number_input("HP", min_value=1, max_value=15, value=2, key="new_hp")
            esc = s3.number_input("Escudo", min_value=0, max_value=10, value=0, key="new_esc")
            kws = st.multiselect("Keywords", KEYWORDS_VALIDAS, key="new_kws")
            etb = selector_efecto("ETB (opcional)", "new_cri_etb")
            datos_doc = {
                "ataque_base": int(atk),
                "vida_base": int(hp),
                "generacion_escudo_base": int(esc),
                "keywords": kws,
            }
            if etb:
                datos_doc["ETB"] = etb
        elif nuevo_tipo in ("HECHIZO_OFENSIVO", "HECHIZO_UTILIDAD"):
            inst = st.checkbox("Es instantaneo (Flash)", value=True, key="new_inst")
            acc = selector_efecto("Accion (obligatoria)", "new_hec_acc", {"efecto": "dano_criatura", "objetivo": "CRIATURA_ENEMIGA", "valor": 2})
            datos_doc = {"es_instantaneo": bool(inst), "accion": acc}
        else:
            ca = st.number_input("Costo habilidad activa", min_value=0, max_value=10, value=1, key="new_art_ca")
            fl = st.checkbox("Flash", value=False, key="new_art_fl")
            act_art = selector_efecto("Activa (opcional)", "new_art_act")
            datos_doc = {"costo_activa": int(ca), "flash": bool(fl)}
            if act_art:
                datos_doc["activa"] = act_art

        if st.button("Insertar carta en MongoDB", type="primary", use_container_width=True):
            doc = {
                "_id": int(nuevo_id),
                "nombre": nuevo_nombre.strip(),
                "costo": int(nuevo_costo),
                "textbox": nuevo_txt.strip(),
                "tipo": nuevo_tipo,
                "datos": datos_doc,
            }
            try:
                inserted = tcg_db.crear_carta(db, doc)
                st.success(f"Carta #{inserted} ('{doc['nombre']}') insertada correctamente.")
                st.rerun()
            except ErrorBD as err:
                st.error(str(err))

    with col_editar:
        st.markdown("### Balancear o eliminar carta existente")
        todas = tcg_db.listar_cartas(db)
        opciones = {f"#{c['_id']} - {c['nombre']} ({c['tipo']})": c for c in todas}
        elegida_lbl = st.selectbox("Selecciona una carta", list(opciones.keys()), key="edit_carta_sel")
        c_obj = opciones[elegida_lbl]

        ed_nombre = st.text_input("Nombre", value=c_obj["nombre"], key=f"ed_nom_{c_obj['_id']}")
        ed_costo = st.number_input("Costo", min_value=0, max_value=10, value=int(c_obj["costo"]), key=f"ed_cos_{c_obj['_id']}")
        ed_txt = st.text_area("Textbox", value=c_obj["textbox"], height=70, key=f"ed_txt_{c_obj['_id']}")

        cambios = {"nombre": ed_nombre.strip(), "costo": int(ed_costo), "textbox": ed_txt.strip()}
        if c_obj["tipo"] == "CRIATURA":
            d = c_obj["datos"]
            e1, e2, e3 = st.columns(3)
            cambios["datos.ataque_base"] = int(e1.number_input("ATK", 0, 20, int(d["ataque_base"]), key=f"ed_atk_{c_obj['_id']}"))
            cambios["datos.vida_base"] = int(e2.number_input("HP", 1, 20, int(d["vida_base"]), key=f"ed_hp_{c_obj['_id']}"))
            cambios["datos.generacion_escudo_base"] = int(e3.number_input("Escudo", 0, 10, int(d["generacion_escudo_base"]), key=f"ed_esc_{c_obj['_id']}"))
        elif c_obj["tipo"] in ("HECHIZO_OFENSIVO", "HECHIZO_UTILIDAD"):
            val_act = int(c_obj["datos"]["accion"]["valor"])
            cambios["datos.accion.valor"] = int(st.number_input("Valor del efecto", 0, 20, val_act, key=f"ed_hv_{c_obj['_id']}"))
        else:
            ca_act = int(c_obj["datos"]["costo_activa"])
            cambios["datos.costo_activa"] = int(st.number_input("Costo activa", 0, 10, ca_act, key=f"ed_ca_{c_obj['_id']}"))

        b1, b2 = st.columns(2)
        if b1.button("Guardar cambios", type="primary", use_container_width=True):
            try:
                tcg_db.actualizar_carta(db, c_obj["_id"], cambios)
                st.success(f"Carta #{c_obj['_id']} actualizada.")
                st.rerun()
            except ErrorBD as err:
                st.error(str(err))

        if b2.button("Eliminar carta", use_container_width=True):
            try:
                tcg_db.eliminar_carta(db, c_obj["_id"])
                st.warning(f"Carta #{c_obj['_id']} eliminada.")
                st.rerun()
            except ErrorBD as err:
                st.error(str(err))


def tab_constructor_mazos(db):
    st.subheader("Constructor y Gestion de Mazos (Regla: 40 cartas, maximo 3 copias)")

    cartas = tcg_db.listar_cartas(db)
    cat_map = {c["_id"]: c for c in cartas}
    mazos = tcg_db.listar_mazos(db)

    modo = st.radio("Modo", ["Editar / Inspeccionar mazo existente", "Crear mazo nuevo"], horizontal=True)

    if modo == "Editar / Inspeccionar mazo existente":
        op_mazos = {f"#{m['_id']} - {m['nombre']}": m for m in mazos}
        sel_m = st.selectbox("Mazo", list(op_mazos.keys()))
        m_actual = op_mazos[sel_m]
        mazo_id = m_actual["_id"]
        nombre_ini = m_actual["nombre"]
        desc_ini = m_actual.get("descripcion", "")
        comp_ini = {int(x["carta_id"]): int(x["cantidad"]) for x in m_actual["composicion"]}
    else:
        mazo_id = tcg_db.siguiente_id(db, "mazos")
        nombre_ini = f"Nuevo Arquetipo #{mazo_id}"
        desc_ini = "Mazo personalizado armado desde la aplicacion BDA."
        comp_ini = {}

    c_n, c_d = st.columns([1, 2])
    nombre_mazo = c_n.text_input("Nombre del mazo", value=nombre_ini, key=f"mz_nom_{mazo_id}_{modo}")
    desc_mazo = c_d.text_input("Descripcion", value=desc_ini, key=f"mz_desc_{mazo_id}_{modo}")

    filas_editor = []
    for c in cartas:
        filas_editor.append({
            "carta_id": int(c["_id"]),
            "nombre": c["nombre"],
            "tipo": c["tipo"],
            "costo": int(c["costo"]),
            "cantidad": int(comp_ini.get(c["_id"], 0)),
        })

    df_edit = st.data_editor(
        pd.DataFrame(filas_editor),
        column_config={
            "carta_id": st.column_config.NumberColumn("ID", disabled=True),
            "nombre": st.column_config.TextColumn("Carta", disabled=True),
            "tipo": st.column_config.TextColumn("Tipo", disabled=True),
            "costo": st.column_config.NumberColumn("Costo", disabled=True),
            "cantidad": st.column_config.NumberColumn("Copias (0-3)", min_value=0, max_value=4, step=1),
        },
        hide_index=True,
        use_container_width=True,
        height=340,
        key=f"editor_mazo_{mazo_id}_{modo}",
    )

    seleccionadas = df_edit[df_edit["cantidad"] > 0]
    total_cartas = int(seleccionadas["cantidad"].sum())
    excede_copias = bool((seleccionadas["cantidad"] > 3).any())

    m1, m2, m3 = st.columns(3)
    m1.metric("Total de cartas", f"{total_cartas} / 40")
    m2.metric("Cartas distintas", len(seleccionadas))
    if total_cartas > 0:
        costo_medio = round(float((seleccionadas["costo"] * seleccionadas["cantidad"]).sum()) / total_cartas, 2)
        m3.metric("Costo medio de mana", costo_medio)

    if total_cartas != 40:
        st.warning("Un mazo reglamentario debe sumar exactamente 40 cartas.")
    if excede_copias:
        st.info("Nota: seleccionaste 4 copias en alguna carta; MongoDB rechazara el guardado por $jsonSchema (maximum: 3).")

    composicion = [
        {"carta_id": int(r["carta_id"]), "cantidad": int(r["cantidad"])}
        for _, r in seleccionadas.iterrows()
    ]

    b1, b2, b3 = st.columns(3)
    if b1.button("Guardar mazo en MongoDB", type="primary", use_container_width=True):
        if not composicion:
            st.error("Agrega al menos una carta al mazo.")
        elif total_cartas != 40 and not excede_copias:
            st.error(f"El mazo tiene {total_cartas} cartas; ajustalo a 40 antes de guardar.")
        else:
            try:
                if modo == "Crear mazo nuevo":
                    doc_m = {
                        "_id": int(mazo_id),
                        "nombre": nombre_mazo.strip(),
                        "descripcion": desc_mazo.strip(),
                        "composicion": composicion,
                    }
                    tcg_db.crear_mazo(db, doc_m)
                    st.success(f"Mazo #{mazo_id} creado en MongoDB.")
                else:
                    tcg_db.actualizar_mazo(db, mazo_id, nombre_mazo.strip(), desc_mazo.strip(), composicion)
                    st.success(f"Mazo #{mazo_id} actualizado.")
                st.rerun()
            except ErrorBD as err:
                st.error(str(err))

    if modo == "Editar / Inspeccionar mazo existente":
        if b2.button("Eliminar este mazo", use_container_width=True):
            if mazo_id in (1, 2):
                st.error("Los mazos base #1 y #2 estan protegidos porque son los predeterminados del juego en C.")
            else:
                try:
                    tcg_db.eliminar_mazo(db, mazo_id)
                    st.warning(f"Mazo #{mazo_id} eliminado.")
                    st.rerun()
                except ErrorBD as err:
                    st.error(str(err))

    if b3.button("Exportar assets/*.json al juego C", use_container_width=True):
        try:
            nc, nm = tcg_db.exportar_assets_juego(db)
            st.success(f"Sincronizado con el motor C: {nc} cartas y {nm} mazos en assets/.")
        except ErrorBD as err:
            st.error(str(err))


def tab_partidas_ingesta(db, origen):
    st.subheader("Importar log real de partida (generado por el motor C/Raylib)")
    mazos = tcg_db.listar_mazos(db)
    op_m = {f"#{m['_id']} - {m['nombre']}": int(m["_id"]) for m in mazos}

    col_up, col_m1, col_m2 = st.columns([2, 1, 1])
    archivo = col_up.file_uploader("Selecciona un archivo logs/partida_*.json", type=["json"])
    m1_lbl = col_m1.selectbox("Mazo usado por Jugador 1", list(op_m.keys()), index=0)
    m2_lbl = col_m2.selectbox("Mazo usado por Villano (J2)", list(op_m.keys()), index=min(1, len(op_m) - 1))

    if archivo is not None and st.button("Validar e insertar partida en MongoDB", type="primary"):
        try:
            datos_json = json.loads(archivo.getvalue().decode("utf-8"))
            oid = tcg_db.insertar_partida_real(db, datos_json, archivo.name, op_m[m1_lbl], op_m[m2_lbl])
            st.success(f"Partida '{archivo.name}' importada con _id={oid}.")
            st.rerun()
        except json.JSONDecodeError as err:
            st.error(f"El archivo no es un JSON valido: {err}")
        except ErrorBD as err:
            st.error(str(err))

    st.divider()
    st.subheader("Historial reciente de partidas en MongoDB")
    partidas = tcg_db.listar_partidas(db, origen=origen, limite=50)
    if partidas:
        df_p = pd.DataFrame(partidas)
        df_p["_id"] = df_p["_id"].astype(str)
        st.dataframe(df_p, use_container_width=True, hide_index=True, height=320)

        with st.expander("Eliminar registro de partida por ObjectId"):
            oid_del = st.selectbox("Partida a eliminar", df_p["_id"].tolist())
            if st.button("Eliminar partida seleccionada"):
                try:
                    tcg_db.eliminar_partida(db, oid_del)
                    st.warning(f"Partida {oid_del} eliminada.")
                    st.rerun()
                except ErrorBD as err:
                    st.error(str(err))
    else:
        st.info("No hay partidas registradas para mostrar.")


def main():
    init_estado()

    if st.session_state.mongo_db is None:
        pantalla_login()
        return

    db = st.session_state.mongo_db
    roles = st.session_state.roles_activos
    es_admin = "readWrite" in roles

    with st.sidebar:
        st.header("Sesion MongoDB")
        st.write(f"**Usuario:** `{st.session_state.usuario_activo}`")
        st.write(f"**Roles:** `{', '.join(roles) or 'sin rol'}`")
        if es_admin:
            st.success("Permisos de lectura y escritura")
        else:
            st.warning("Modo solo lectura (RBAC)")

        if not es_admin and st.button("Probar bloqueo RBAC", use_container_width=True):
            try:
                tcg_db.crear_carta(db, {"_id": 9999, "nombre": "Prueba", "costo": 1, "textbox": "", "tipo": "CRIATURA", "datos": {}})
            except ErrorBD as err:
                st.error(str(err))

        st.divider()
        origen_sel = st.selectbox("Origen de partidas", ["TODAS", "REAL", "SINTETICA"])
        st.divider()
        if st.button("Cerrar sesion", use_container_width=True):
            cerrar_sesion()
            st.rerun()

    st.title("Analitica de Metagame — El Conclave de las Cuatro Sendas")
    if es_admin:
        t1, t2, t3, t4, t5 = st.tabs([
            "Resumen Metagame",
            "Cartas, Tablero y Pila LIFO",
            "CRUD Cartas",
            "Constructor de Mazos",
            "Ingesta y Partidas",
        ])
        with t1: tab_metagame(db, origen_sel)
        with t2: tab_cartas_tablero(db, origen_sel)
        with t3: tab_crud_cartas(db)
        with t4: tab_constructor_mazos(db)
        with t5: tab_partidas_ingesta(db, origen_sel)
    else:
        t1, t2 = st.tabs(["Resumen Metagame", "Cartas, Tablero y Pila LIFO"])
        with t1: tab_metagame(db, origen_sel)
        with t2: tab_cartas_tablero(db, origen_sel)


if __name__ == "__main__":
    main()