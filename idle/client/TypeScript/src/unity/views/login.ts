import { computed } from "@preact/signals-core";
import type { LoginViewModel } from "../../presentation/view-models/login.js";
import { active, button, input, label, text, view } from "../binding/view.js";

export const loginView = view<LoginViewModel>("UI/LoginScreen", {
  idInput: input(vm => vm.loginId),
  loginButton: button(vm => vm.login(), { enabled: vm => vm.canLogin }),
  statusText: text(vm => vm.status),
  statusRow: active(vm => computed(() => vm.status.value !== "")),
  titleLabel: label("login.title"),
  loginLabel: label("login.button"),
  idPlaceholder: label("login.idPlaceholder"),
});
