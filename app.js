const lightbox = document.querySelector(".lightbox");

if (lightbox && typeof lightbox.showModal === "function") {
    const enlarged = lightbox.querySelector("img");
    const caption = lightbox.querySelector("p");
    let opener;

    document.querySelectorAll(".shot-link").forEach((link) => {
        link.addEventListener("click", (event) => {
            if (event.defaultPrevented || event.metaKey || event.ctrlKey || event.shiftKey || event.altKey) return;

            const thumbnail = link.querySelector("img");
            opener = link;
            enlarged.src = link.href;
            enlarged.alt = thumbnail.alt;
            caption.textContent = link.closest("figure").querySelector("figcaption").textContent;
            lightbox.showModal();
            event.preventDefault();
        });
    });

    lightbox.addEventListener("click", (event) => {
        if (event.target === lightbox) lightbox.close();
    });

    lightbox.addEventListener("close", () => {
        enlarged.removeAttribute("src");
        opener?.focus();
        opener = undefined;
    });
}
